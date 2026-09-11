#include "tmp102.h"
#include <stdio.h>

float tmp102_raw_to_celsius(uint16_t raw16)
{
    /* Les 12 bits utiles sont en position [15:4] */
    int16_t temp_raw = (int16_t)(raw16 >> 4);

    /* Extension de signe sur 12 bits -> 16 bits (complément à 2) */
    if (temp_raw & 0x0800)
    {
        temp_raw |= (int16_t)0xF000;
    }

    return (float)temp_raw * 0.0625f;
}

size_t tmp102_format_uart_frame(float celsius, char *out_buf, size_t out_buf_len)
{
    if (out_buf == NULL || out_buf_len == 0)
    {
        return 0;
    }

    int written = snprintf(out_buf, out_buf_len, "T=%.2fC\r\n", (double)celsius);

    if (written < 0 || (size_t)written >= out_buf_len)
    {
        return 0; /* tronqué ou erreur */
    }

    return (size_t)written;
}

/* tmp102_read_celsius() n'est PAS défini ici : c'est la partie qui dépend
 * du HAL I2C (HAL_I2C_Mem_Read). Elle est implémentée dans main.c pour la
 * cible réelle / simulée, et remplacée par un mock dans les tests unitaires. */
