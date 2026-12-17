
#include "uart.h"
#include "stm32f103xb.h"

// USART3 uses PB10 for TX and PB11 for RX
void uart_init(void)
{
    // Enable GPIOB and USART3 clocks
    RCC->APB2ENR |= RCC_APB2ENR_IOPBEN;
    RCC->APB1ENR |= RCC_APB1ENR_USART3EN;

    // Set PB10 to alternate-function push-pull, 50 MHz
    GPIOB->CRH &= ~(0xFU << 8);
    GPIOB->CRH |=  (0xBU << 8);

    // Set PB11 as floating input
    GPIOB->CRH &= ~(0xFU << 12);
    GPIOB->CRH |=  (0x4U << 12);

    // Configure USART3 for 115200 baud at 8 MHz PCLK1
    USART3->CR1 = 0U;
    USART3->CR2 = 0U;
    USART3->CR3 = 0U;
    USART3->BRR = 0x45U;

    // Enable transmitter, receiver and USART
    USART3->CR1 |= USART_CR1_TE | USART_CR1_RE;
    USART3->CR1 |= USART_CR1_UE;
}

// Send one character
void UART_SendChar(char character)
{
    // Wait until the transmit data register is empty
    while ((USART3->SR & USART_SR_TXE) == 0U)
    {
    }

    USART3->DR = (uint16_t)character;
}

// Send a string
void uart_print(const char *text)
{
    if (text == 0)
    {
        return;
    }

    while (*text != '\0')
    {
        UART_SendChar(*text);
        text++;
    }
}

// Send the three sensor readings
void UART_SendSensorData(uint16_t sensor_1,
                         uint16_t sensor_2,
                         uint16_t sensor_3)
{
    char text[40];
    uint8_t position = 0U;
    uint16_t value;

    // Format sensor 1
    text[position++] = 'S';
    text[position++] = '1';
    text[position++] = '=';

    value = sensor_1;
    if (value >= 1000U) text[position++] = (char)('0' + value / 1000U);
    if (value >= 100U)  text[position++] = (char)('0' + (value / 100U) % 10U);
    if (value >= 10U)   text[position++] = (char)('0' + (value / 10U) % 10U);
    text[position++] = (char)('0' + value % 10U);

    text[position++] = ',';
    text[position++] = 'S';
    text[position++] = '2';
    text[position++] = '=';

    // Format sensor 2
    value = sensor_2;
    if (value >= 1000U) text[position++] = (char)('0' + value / 1000U);
    if (value >= 100U)  text[position++] = (char)('0' + (value / 100U) % 10U);
    if (value >= 10U)   text[position++] = (char)('0' + (value / 10U) % 10U);
    text[position++] = (char)('0' + value % 10U);

    text[position++] = ',';
    text[position++] = 'S';
    text[position++] = '3';
    text[position++] = '=';

    // Format sensor 3
    value = sensor_3;
    if (value >= 1000U) text[position++] = (char)('0' + value / 1000U);
    if (value >= 100U)  text[position++] = (char)('0' + (value / 100U) % 10U);
    if (value >= 10U)   text[position++] = (char)('0' + (value / 10U) % 10U);
    text[position++] = (char)('0' + value % 10U);

    text[position++] = '\r';
    text[position++] = '\n';
    text[position] = '\0';

    uart_print(text);
}

