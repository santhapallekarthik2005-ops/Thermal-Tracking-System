#ifndef LINUX_UART_H
#define LINUX_UART_H

#include <stdint.h>
#include "spi_master.h"

/* Set up USART2 for 115200 baud on PA2/PA3. */
void linux_uart_init(void);

/* Send one string. Blocking. */
void linux_uart_send_string(const char *text);

/* Send one single character. */
void linux_uart_send_char(char c);

/* Send system status: BLACKPILL=ONLINE,BLUEPILL=ONLINE,HB=42 */
void linux_uart_send_status(uint8_t blackpill_online,
                            uint8_t bluepill_online,
                            uint8_t heartbeat);

/* Send thermal frame: THERMAL,S1=1200,S2=1300,S3=1400,DIR=LEFT,SERVO=1500,SPI=OK */
void linux_uart_send_thermal(const ThermalFrame *frame);

#endif