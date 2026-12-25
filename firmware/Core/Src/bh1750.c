#include "bh1750.h"
#include <stdio.h>

float bh1750_raw_to_lux(uint16_t raw16)
{
    return (float)raw16 / 1.2f;
}

size_t bh1750_format_uart_frame(float lux, char *out_buf, size_t out_buf_len)
{
    if (out_buf == NULL || out_buf_len == 0)
    {
        return 0;
    }

    int written = snprintf(out_buf, out_buf_len, "L=%.0flx\r\n", (double)lux);

    if (written < 0 || (size_t)written >= out_buf_len)
    {
        return 0;
    }

    return (size_t)written;
}

/* bh1750_read_lux() n'est PAS definie ici : implementee dans main.c
 * (depend du HAL I2C). */
