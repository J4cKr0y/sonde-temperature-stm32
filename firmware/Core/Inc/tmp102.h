/**
 * @file    tmp102.h
 * @brief   Driver TMP102 (capteur de température I2C) - couche portable.
 *
 * La logique de conversion et de formatage est volontairement séparée
 * des appels HAL (I2C_HAL_*) afin de pouvoir être testée unitairement
 * sur PC (host), sans microcontrôleur ni simulateur.
 */
#ifndef TMP102_H
#define TMP102_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

#define TMP102_I2C_ADDR         0x48u   /* ADD0 relié à GND */
#define TMP102_REG_TEMPERATURE  0x00u

/**
 * @brief Convertit la valeur brute 16 bits lue dans le registre TEMP
 *        du TMP102 en degrés Celsius.
 *
 * Format TMP102 : 12 bits, complément à 2, justifié à gauche dans
 * les 16 bits (bits [15:4]), résolution 0.0625 °C / LSB.
 *
 * @param raw16 Valeur brute (MSB<<8 | LSB) telle que reçue sur le bus I2C.
 * @return Température en degrés Celsius.
 */
float tmp102_raw_to_celsius(uint16_t raw16);

/**
 * @brief Formate une température en chaîne à envoyer sur l'UART.
 *
 * Exemple de sortie : "T=21.56C\r\n"
 *
 * @param celsius     Température à formater.
 * @param out_buf     Buffer de sortie (doit être non NULL).
 * @param out_buf_len Taille du buffer.
 * @return Nombre d'octets écrits (hors terminateur nul), ou 0 si erreur/buffer trop petit.
 */
size_t tmp102_format_uart_frame(float celsius, char *out_buf, size_t out_buf_len);

/* ---- Couche matérielle (implémentée avec HAL STM32 dans tmp102_hal.c) ---- */

/**
 * @brief Lit la température courante sur le bus I2C et la convertit en °C.
 *        Nécessite une implémentation liée au HAL (voir main.c).
 *
 * @param out_celsius Pointeur de sortie.
 * @return true si la lecture a réussi.
 */
bool tmp102_read_celsius(float *out_celsius);

#ifdef __cplusplus
}
#endif

#endif /* TMP102_H */
