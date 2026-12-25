/**
 * @file    bh1750.h
 * @brief   Driver BH1750 (capteur de luminosité I2C) - couche portable.
 *
 * Protocole : écriture d'un octet de commande ("power on" puis mode
 * "continuous high-resolution"), puis lecture de 2 octets (valeur brute
 * big-endian). Lux = raw / 1.2 (facteur datasheet).
 */
#ifndef BH1750_H
#define BH1750_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

#define BH1750_I2C_ADDR       0x23u /* ADDR relié à GND */
#define BH1750_CMD_POWER_ON   0x01u
#define BH1750_CMD_CONT_H_RES 0x10u /* mode continu, haute résolution */

/**
 * @brief Convertit la valeur brute 16 bits en lux.
 */
float bh1750_raw_to_lux(uint16_t raw16);

/**
 * @brief Formate une luminosité en chaîne à envoyer sur l'UART.
 * Exemple de sortie : "L=320lx\r\n"
 */
size_t bh1750_format_uart_frame(float lux, char *out_buf, size_t out_buf_len);

/**
 * @brief Lit la luminosité courante sur le bus I2C. Implémentée avec
 *        le HAL STM32 dans main.c.
 */
bool bh1750_read_lux(float *out_lux);

#ifdef __cplusplus
}
#endif

#endif /* BH1750_H */
