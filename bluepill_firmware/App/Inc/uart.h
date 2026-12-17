
#ifndef UART_H
#define UART_H

#include <stdint.h>

// Initialize USART3 at 115200 baud
void uart_init(void);

// Send one character
void UART_SendChar(char character);

// Send a string
void uart_print(const char *text);

// Send the three sensor readings
void UART_SendSensorData(uint16_t sensor_1,
                         uint16_t sensor_2,
                         uint16_t sensor_3);

#endif

