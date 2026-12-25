#include "sht31.h"
#include <stdio.h>

float sht31_raw_to_humidity_percent(uint16_t raw16)
{
    return (float)raw16 * 100.0f / 65535.0f;
}

size_t sht31_format_uart_frame(float humidity_percent, char *out_buf, size_t out_buf_len)
{
    if (out_buf == NULL || out_buf_len == 0)
    {
        return 0;
    }

    int written = snprintf(out_buf, out_buf_len, "H=%.2f%%\r\n", (double)humidity_percent);

    if (written < 0 || (size_t)written >= out_buf_len)
    {
        return 0;
    }

    return (size_t)written;
}

/* sht31_read_humidity() n'est PAS definie ici : implementee dans
 * main.c (depend du HAL I2C). */
