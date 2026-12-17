#include "linux_uart.h"
#include "stm32f4xx_hal.h"

/*
 * USART2 direct register access.
 * Kept from the original implementation because it is
 * already verified working with a logic analyzer.
 * The Black Pill uses HSI at 16 MHz, BRR = 139 gives
 * approximately 115107 baud which is fine at 115200.
 */
#define USART2_BASE 0x40004400U
#define USART2_SR   (*(volatile uint32_t *)(USART2_BASE + 0x00U))
#define USART2_DR   (*(volatile uint32_t *)(USART2_BASE + 0x04U))
#define USART2_BRR  (*(volatile uint32_t *)(USART2_BASE + 0x08U))
#define USART2_CR1  (*(volatile uint32_t *)(USART2_BASE + 0x0CU))

#define USART_SR_TXE (1U << 7)
#define USART_CR1_TE (1U << 3)
#define USART_CR1_RE (1U << 2)
#define USART_CR1_UE (1U << 13)

void linux_uart_send_char(char c)
{
    while ((USART2_SR & USART_SR_TXE) == 0U)
    {
    }
    USART2_DR = (uint32_t)(uint8_t)c;
}

void linux_uart_send_string(const char *text)
{
    if (text == 0)
    {
        return;
    }
    while (*text != '\0')
    {
        linux_uart_send_char(*text);
        text++;
    }
}

/* Write an unsigned byte as decimal text. */
static void u8_to_text(uint8_t value, char *out)
{
    if (value >= 100U) { *out++ = (char)('0' + (value / 100U) % 10U); }
    if (value >= 10U)  { *out++ = (char)('0' + (value / 10U) % 10U); }
    *out++ = (char)('0' + value % 10U);
    *out = '\0';
}

/* Write an unsigned 16-bit value as decimal text. */
static void u16_to_text(uint16_t value, char *out)
{
    if (value >= 10000U) { *out++ = (char)('0' + (value / 10000U) % 10U); }
    if (value >= 1000U)  { *out++ = (char)('0' + (value / 1000U) % 10U); }
    if (value >= 100U)   { *out++ = (char)('0' + (value / 100U) % 10U); }
    if (value >= 10U)    { *out++ = (char)('0' + (value / 10U) % 10U); }
    *out++ = (char)('0' + value % 10U);
    *out = '\0';
}

/* Map direction code to a word. */
static const char *direction_name(uint8_t code)
{
    switch (code)
    {
        case 0U: return "NONE";
        case 1U: return "TOP";
        case 2U: return "RIGHT";
        case 3U: return "LEFT";
        case 4U: return "UNKNOWN";
        default: return "?";
    }
}

void linux_uart_init(void)
{
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOAEN;
    RCC->APB1ENR |= RCC_APB1ENR_USART2EN;

    /* PA2 and PA3 alternate function 7 (USART2). */
    GPIOA->AFR[0] &= ~((0xFU << 8) | (0xFU << 12));
    GPIOA->AFR[0] |=  ((7U << 8) | (7U << 12));
    GPIOA->MODER  &= ~((3U << 4) | (3U << 6));
    GPIOA->MODER  |=  ((2U << 4) | (2U << 6));

    USART2_BRR = 139U;

    USART2_CR1 = USART_CR1_TE | USART_CR1_RE | USART_CR1_UE;

    linux_uart_send_string("BLACKPILL_BOOT=OK\r\n");
}

void linux_uart_send_status(uint8_t blackpill_online,
                            uint8_t bluepill_online,
                            uint8_t heartbeat)
{
    char buf[8];

    linux_uart_send_string("BLACKPILL=");
    linux_uart_send_string(blackpill_online ? "ONLINE" : "OFFLINE");
    linux_uart_send_string(",BLUEPILL=");
    linux_uart_send_string(bluepill_online ? "ONLINE" : "OFFLINE");
    linux_uart_send_string(",HB=");
    u8_to_text(heartbeat, buf);
    linux_uart_send_string(buf);
    linux_uart_send_string("\r\n");
}

void linux_uart_send_thermal(const ThermalFrame *frame)
{
    char buf[8];

    if (frame == 0)
    {
        return;
    }

    linux_uart_send_string("THERMAL,S1=");
    u16_to_text(frame->sensor_1, buf);
    linux_uart_send_string(buf);

    linux_uart_send_string(",S2=");
    u16_to_text(frame->sensor_2, buf);
    linux_uart_send_string(buf);

    linux_uart_send_string(",S3=");
    u16_to_text(frame->sensor_3, buf);
    linux_uart_send_string(buf);

    linux_uart_send_string(",DIR=");
    linux_uart_send_string(direction_name(frame->direction));

    linux_uart_send_string(",SERVO=");
    u16_to_text(frame->servo_us, buf);
    linux_uart_send_string(buf);

    linux_uart_send_string(",SPI=OK\r\n");
}