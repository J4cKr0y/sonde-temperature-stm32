/**
 * @file    sht31.h
 * @brief   Driver SHT31 (capteur d'humidité I2C) - couche portable.
 *
 * On utilise ici uniquement l'humidité relative (le TMP102 fournit déjà
 * la température). Le SHT31 répond en une seule trame de 6 octets :
 * [tempMSB, tempLSB, tempCRC, humMSB, humLSB, humCRC] — le CRC n'est pas
 * vérifié ici (simplification assumée, comme pour le reste du projet).
 */
#ifndef SHT31_H
#define SHT31_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

#define SHT31_I2C_ADDR 0x44u /* ADDR relié à GND */

/**
 * @brief Convertit la valeur brute 16 bits d'humidité en pourcentage.
 * Formule datasheet : RH% = 100 * raw / 65535.
 */
float sht31_raw_to_humidity_percent(uint16_t raw16);

/**
 * @brief Formate une humidité en chaîne à envoyer sur l'UART.
 * Exemple de sortie : "H=45.00%\r\n"
 */
size_t sht31_format_uart_frame(float humidity_percent, char *out_buf, size_t out_buf_len);

/**
 * @brief Lit l'humidité courante sur le bus I2C. Implémentée avec le
 *        HAL STM32 dans main.c.
 */
bool sht31_read_humidity(float *out_humidity_percent);

#ifdef __cplusplus
}
#endif

#endif /* SHT31_H */
