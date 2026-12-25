/**
 * @file main.c
 * @brief Sonde de température STM32 + I2C (TMP102) + UART.
 *
 * Cible : STM32F407VG (carte STM32F4 Discovery), simulée sous Renode.
 * - I2C1 : lecture du capteur TMP102 toutes les secondes, cadencee par
 *   interruption TIM2
 * - USART2 : envoi des mesures formatées ("T=21.56C\r\n") à 115200 bauds
 * - Bouton utilisateur (PA0) : bascule mode "lecture continue" / "pause",
 *   par interruption EXTI0, avec debounce logiciel (voir debounce.c)
 *
 * NOTE : ce fichier utilise l'API STM32Cube HAL (HAL_I2C_*, HAL_UART_*,
 * HAL_TIM_*). Il se compile avec la toolchain arm-none-eabi-gcc + le
 * pack STM32CubeF4, ou se charge directement dans Renode via le .elf
 * produit par cette toolchain (voir sim/stm32_tmp102.resc).
 */
#include "stm32f4xx_hal.h"
#include "tmp102.h"
#include "sht31.h"
#include "bh1750.h"
#include "debounce.h"
#include <string.h>
#include <stdio.h>

I2C_HandleTypeDef  hi2c1;
UART_HandleTypeDef huart2;
TIM_HandleTypeDef  htim2;

static volatile bool     g_sampling_enabled = true;
static volatile bool     g_tick_flag        = false;
static debounce_t        g_button_db;

static void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_I2C1_Init(void);
static void MX_USART2_UART_Init(void);
static void MX_TIM2_Init(void);
static void read_and_report_all_sensors(void);

/* ---- Couche matérielle du driver TMP102 (dépend du HAL) ---- */
bool tmp102_read_celsius(float *out_celsius)
{
    uint8_t reg = TMP102_REG_TEMPERATURE;
    uint8_t raw[3] = {0}; /* 3e octet = octet factice, ignore */

    /* Ecriture et lecture separees en deux transactions distinctes
     * (chacune avec son propre STOP), plutot que HAL_I2C_Mem_Read qui
     * genere un repeated-START. Ce repeated-START semble declencher a
     * tort le flag BERR (bus error) dans le modele I2C de Renode, qui
     * reste ensuite bloque et gele les transactions suivantes. Cette
     * version en deux temps evite le probleme, et reste un usage I2C
     * parfaitement valide (y compris sur le vrai TMP102).
     *
     * On lit 3 octets (au lieu de 2) : la reception d'exactement 2
     * octets est un cas special tres delicat du controleur I2C STM32
     * (manipulation du bit POS documentee a part dans la datasheet),
     * visiblement mal reproduit par le modele Renode. Lire 3 octets
     * bascule le HAL sur l'algorithme generique "N>2 octets", plus
     * simple et robuste ; le 3e octet recu est ignore. */
    if (HAL_I2C_Master_Transmit(&hi2c1, (TMP102_I2C_ADDR << 1), &reg, 1, 100) != HAL_OK)
    {
        return false;
    }

    if (HAL_I2C_Master_Receive(&hi2c1, (TMP102_I2C_ADDR << 1), raw, sizeof(raw), 100) != HAL_OK)
    {
        return false;
    }

    uint16_t raw16 = ((uint16_t)raw[0] << 8) | (uint16_t)raw[1];
    *out_celsius = tmp102_raw_to_celsius(raw16);
    return true;
}

/* ---- Couche matérielle du driver SHT31 (humidité) ---- */
bool sht31_read_humidity(float *out_humidity_percent)
{
    uint8_t cmd[2] = {0x24, 0x00}; /* mesure "single shot", sans clock stretching */
    uint8_t raw[6] = {0};

    if (HAL_I2C_Master_Transmit(&hi2c1, (SHT31_I2C_ADDR << 1), cmd, sizeof(cmd), 100) != HAL_OK)
    {
        return false;
    }

    /* Trame complete de 6 octets (temp + humidite + CRC) : pas de cas
     * special "2 octets" ici, donc pas besoin du meme contournement que
     * pour le TMP102. */
    if (HAL_I2C_Master_Receive(&hi2c1, (SHT31_I2C_ADDR << 1), raw, sizeof(raw), 100) != HAL_OK)
    {
        return false;
    }

    uint16_t raw_hum = ((uint16_t)raw[3] << 8) | (uint16_t)raw[4];
    *out_humidity_percent = sht31_raw_to_humidity_percent(raw_hum);
    return true;
}

/* ---- Couche matérielle du driver BH1750 (luminosité) ---- */
bool bh1750_read_lux(float *out_lux)
{
    uint8_t power_cmd = BH1750_CMD_POWER_ON;
    uint8_t mode_cmd  = BH1750_CMD_CONT_H_RES;
    uint8_t raw[3]    = {0}; /* 3e octet factice, meme contournement que TMP102 */

    if (HAL_I2C_Master_Transmit(&hi2c1, (BH1750_I2C_ADDR << 1), &power_cmd, 1, 100) != HAL_OK)
    {
        return false;
    }
    if (HAL_I2C_Master_Transmit(&hi2c1, (BH1750_I2C_ADDR << 1), &mode_cmd, 1, 100) != HAL_OK)
    {
        return false;
    }
    if (HAL_I2C_Master_Receive(&hi2c1, (BH1750_I2C_ADDR << 1), raw, sizeof(raw), 100) != HAL_OK)
    {
        return false;
    }

    uint16_t raw16 = ((uint16_t)raw[0] << 8) | (uint16_t)raw[1];
    *out_lux = bh1750_raw_to_lux(raw16);
    return true;
}

/* Lit les trois capteurs I2C (temperature, humidite, luminosite) et
 * envoie une ligne par capteur sur l'UART. Factorisee pour etre
 * appelee a la fois au demarrage (lecture immediate) et a chaque tick
 * de la boucle principale. */
static void read_and_report_all_sensors(void)
{
    float celsius = 0.0f;
    if (tmp102_read_celsius(&celsius))
    {
        char frame[32];
        size_t len = tmp102_format_uart_frame(celsius, frame, sizeof(frame));
        if (len > 0)
        {
            HAL_UART_Transmit(&huart2, (uint8_t *)frame, len, HAL_MAX_DELAY);
        }
    }
    else
    {
        const char *err = "ERR I2C TMP102\r\n";
        HAL_UART_Transmit(&huart2, (uint8_t *)err, strlen(err), HAL_MAX_DELAY);
    }

    float humidity = 0.0f;
    if (sht31_read_humidity(&humidity))
    {
        char frame[32];
        size_t len = sht31_format_uart_frame(humidity, frame, sizeof(frame));
        if (len > 0)
        {
            HAL_UART_Transmit(&huart2, (uint8_t *)frame, len, HAL_MAX_DELAY);
        }
    }
    else
    {
        const char *err = "ERR I2C SHT31\r\n";
        HAL_UART_Transmit(&huart2, (uint8_t *)err, strlen(err), HAL_MAX_DELAY);
    }

    float lux = 0.0f;
    if (bh1750_read_lux(&lux))
    {
        char frame[32];
        size_t len = bh1750_format_uart_frame(lux, frame, sizeof(frame));
        if (len > 0)
        {
            HAL_UART_Transmit(&huart2, (uint8_t *)frame, len, HAL_MAX_DELAY);
        }
    }
    else
    {
        const char *err = "ERR I2C BH1750\r\n";
        HAL_UART_Transmit(&huart2, (uint8_t *)err, strlen(err), HAL_MAX_DELAY);
    }
}

/* Interruption TIM2 : declenche un echantillonnage toutes les secondes.
 * Le handler d'interruption lui-meme (TIM2_IRQHandler, plus bas) ne
 * fait que relayer vers le HAL, qui appelle ce callback -- on y reste
 * volontairement minimal (pose juste un drapeau), le vrai travail
 * (I2C, UART) se fait dans la boucle principale, hors contexte
 * d'interruption. */
void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
    if (htim->Instance == TIM2)
    {
        g_tick_flag = true;
    }
}

/* Interruption EXTI0 : bouton utilisateur PA0. Meme principe : minimal
 * dans le callback, juste la mise a jour du debounce et la bascule
 * d'etat. */
void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin)
{
    if (GPIO_Pin == GPIO_PIN_0)
    {
        bool raw_state = (HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_0) == GPIO_PIN_SET);
        uint32_t now = HAL_GetTick();

        if (debounce_update(&g_button_db, raw_state, now) && raw_state)
        {
            g_sampling_enabled = !g_sampling_enabled;
        }
    }
}

int main(void)
{
    HAL_Init();
    SystemClock_Config();

    MX_GPIO_Init();
    MX_I2C1_Init();
    MX_USART2_UART_Init();
    MX_TIM2_Init();

    debounce_init(&g_button_db, false);
    HAL_TIM_Base_Start_IT(&htim2);

    const char *hello = "Sonde temperature STM32 - pret\r\n";
    HAL_UART_Transmit(&huart2, (uint8_t *)hello, strlen(hello), HAL_MAX_DELAY);

    /* Une lecture immediate au demarrage, independante du timer, pour
     * afficher une premiere valeur sans attendre le premier tick. */
    read_and_report_all_sensors();

    while (1)
    {
        if (g_tick_flag)
        {
            g_tick_flag = false;

            if (g_sampling_enabled)
            {
                read_and_report_all_sensors();
            }
        }
    }
}

/* ---- Initialisations périphériques (générées façon STM32CubeMX) ---- */

static void MX_I2C1_Init(void)
{
    __HAL_RCC_GPIOB_CLK_ENABLE();
    __HAL_RCC_I2C1_CLK_ENABLE();

    GPIO_InitTypeDef gpio = {0};
    gpio.Pin       = GPIO_PIN_6 | GPIO_PIN_9; /* PB6=SCL, PB9=SDA (STM32F4 Discovery) */
    gpio.Mode      = GPIO_MODE_AF_OD;
    gpio.Pull      = GPIO_PULLUP;
    gpio.Speed     = GPIO_SPEED_FREQ_HIGH;
    gpio.Alternate = GPIO_AF4_I2C1;
    HAL_GPIO_Init(GPIOB, &gpio);

    hi2c1.Instance             = I2C1;
    hi2c1.Init.ClockSpeed      = 100000;
    hi2c1.Init.DutyCycle       = I2C_DUTYCYCLE_2;
    hi2c1.Init.OwnAddress1     = 0;
    hi2c1.Init.AddressingMode  = I2C_ADDRESSINGMODE_7BIT;
    hi2c1.Init.DualAddressMode = I2C_DUALADDRESS_DISABLE;
    hi2c1.Init.GeneralCallMode = I2C_GENERALCALL_DISABLE;
    hi2c1.Init.NoStretchMode   = I2C_NOSTRETCH_DISABLE;
    HAL_I2C_Init(&hi2c1);
}

static void MX_USART2_UART_Init(void)
{
    __HAL_RCC_USART2_CLK_ENABLE();

    GPIO_InitTypeDef gpio = {0};
    gpio.Pin       = GPIO_PIN_2 | GPIO_PIN_3; /* PA2=TX, PA3=RX */
    gpio.Mode      = GPIO_MODE_AF_PP;
    gpio.Pull      = GPIO_NOPULL;
    gpio.Speed     = GPIO_SPEED_FREQ_HIGH;
    gpio.Alternate = GPIO_AF7_USART2;
    HAL_GPIO_Init(GPIOA, &gpio);

    huart2.Instance          = USART2;
    huart2.Init.BaudRate     = 115200;
    huart2.Init.WordLength   = UART_WORDLENGTH_8B;
    huart2.Init.StopBits     = UART_STOPBITS_1;
    huart2.Init.Parity       = UART_PARITY_NONE;
    huart2.Init.Mode         = UART_MODE_TX_RX;
    huart2.Init.HwFlowCtl    = UART_HWCONTROL_NONE;
    huart2.Init.OverSampling = UART_OVERSAMPLING_16;
    HAL_UART_Init(&huart2);
}

static void MX_TIM2_Init(void)
{
    __HAL_RCC_TIM2_CLK_ENABLE();
    HAL_NVIC_SetPriority(TIM2_IRQn, 3, 0);
    HAL_NVIC_EnableIRQ(TIM2_IRQn);

    /* Horloge APB1 timer a 84 MHz (config par defaut Discovery) :
     * prescaler 8399 -> 10 kHz, periode 9999 -> tick toutes les 1.0 s. */
    htim2.Instance               = TIM2;
    htim2.Init.Prescaler         = 8399;
    htim2.Init.CounterMode       = TIM_COUNTERMODE_UP;
    htim2.Init.Period            = 9999;
    htim2.Init.ClockDivision     = TIM_CLOCKDIVISION_DIV1;
    htim2.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
    HAL_TIM_Base_Init(&htim2);
}

/* Ces deux handlers d'interruption remplacent (par nom identique) les
 * "weak" définis dans startup_stm32f407xx.s. Normalement générés dans
 * stm32f4xx_it.c par CubeMX ; ce projet créé manuellement ne les a pas,
 * donc on les définit directement ici. */
void TIM2_IRQHandler(void)
{
    HAL_TIM_IRQHandler(&htim2);
}

void EXTI0_IRQHandler(void)
{
    HAL_GPIO_EXTI_IRQHandler(GPIO_PIN_0);
}

/* Correctif de la cause racine identifiee lors du debug en simulation
 * (voir docs/COMPTE_RENDU.md) : HAL_Init() active automatiquement
 * l'interruption SysTick en interne, meme sans usage explicite de
 * HAL_Delay. Sans cette implementation, chaque declenchement (des le
 * tout premier tick) tombait dans le gestionnaire de repli par defaut
 * et y restait piege pour toujours -- c'etait la vraie cause de tous
 * les blocages rencontres, pas une limitation de TIM2 ou d'EXTI0. */
void SysTick_Handler(void)
{
    HAL_IncTick();
}

static void MX_GPIO_Init(void)
{
    __HAL_RCC_GPIOA_CLK_ENABLE();

    /* Bouton utilisateur en interruption EXTI0 (front montant). Un
     * pull-down est ajoute par prudence pour eviter tout niveau
     * logique indetermine sur une broche non cablee. */
    GPIO_InitTypeDef GPIO_InitStruct = {0};
    GPIO_InitStruct.Pin  = GPIO_PIN_0;
    GPIO_InitStruct.Mode = GPIO_MODE_IT_RISING;
    GPIO_InitStruct.Pull = GPIO_PULLDOWN;
    HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

    HAL_NVIC_SetPriority(EXTI0_IRQn, 2, 0);
    HAL_NVIC_EnableIRQ(EXTI0_IRQn);
}

static void SystemClock_Config(void)
{
    /* Config horloge standard pour STM32F4 Discovery : HSE 8MHz -> 168MHz. */
    RCC_OscInitTypeDef RCC_OscInitStruct = {0};
    RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

    RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
    RCC_OscInitStruct.HSEState       = RCC_HSE_ON;
    RCC_OscInitStruct.PLL.PLLState   = RCC_PLL_ON;
    RCC_OscInitStruct.PLL.PLLSource  = RCC_PLLSOURCE_HSE;
    RCC_OscInitStruct.PLL.PLLM       = 8;
    RCC_OscInitStruct.PLL.PLLN       = 336;
    RCC_OscInitStruct.PLL.PLLP       = RCC_PLLP_DIV2;
    RCC_OscInitStruct.PLL.PLLQ       = 7;
    HAL_RCC_OscConfig(&RCC_OscInitStruct);

    RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_SYSCLK
                                 | RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2;
    RCC_ClkInitStruct.SYSCLKSource   = RCC_SYSCLKSOURCE_PLLCLK;
    RCC_ClkInitStruct.AHBCLKDivider  = RCC_SYSCLK_DIV1;
    RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV4;
    RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV2;
    HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_5);
}
