#include "spi.h"
#include <stdint.h>

/* RCC */
#define rcc_apb1enr (*(volatile uint32_t *)0x4002101CU)
#define rcc_apb2enr (*(volatile uint32_t *)0x40021018U)

/* GPIOB */
#define gpiob_crh   (*(volatile uint32_t *)0x40010C04U)

/* SPI2 */
#define spi2_cr1    (*(volatile uint32_t *)0x40003800U)
#define spi2_cr2    (*(volatile uint32_t *)0x40003804U)
#define spi2_sr     (*(volatile uint32_t *)0x40003808U)
#define spi2_dr     (*(volatile uint32_t *)0x4000380CU)

#define nvic_iser1  (*(volatile uint32_t *)0xE000E104U)
#define primask_reg (*(volatile uint32_t *)0xE000E410U)

#define gpiob_clock_enable (1U << 3)
#define spi2_clock_enable  (1U << 14)

#define spi_enable         (1U << 6)
#define spi_rxne_interrupt (1U << 6)
#define spi_rx_ready       (1U << 0)
#define spi_overrun        (1U << 6)

#define spi2_irq_enable    (1U << 4)

#define SPI_SYNC_BYTE 0xAAU

/*
 * Double-buffered frame serving.
 * Main loop fills pending_buffer and sets pending_ready.
 * ISR swaps to active_buffer at frame boundary.
 * Guarantees coherent 16-byte frames on the wire, no tearing.
 */
static volatile uint8_t buffer_a[SPI_FRAME_SIZE];
static volatile uint8_t buffer_b[SPI_FRAME_SIZE];
static volatile uint8_t *active_buffer;
static volatile uint8_t *pending_buffer;
static volatile uint8_t pending_ready = 0U;
static volatile uint8_t tx_index = 0U;
static volatile uint8_t frame_seq = 0U;

static uint8_t crc8(const uint8_t *data, uint8_t len)
{
    uint8_t crc = 0x00U;
    uint8_t i;
    uint8_t b;
    for (i = 0U; i < len; i++)
    {
        crc ^= data[i];
        for (b = 0U; b < 8U; b++)
        {
            if ((crc & 0x80U) != 0U)
            {
                crc = (uint8_t)((crc << 1) ^ 0x07U);
            }
            else
            {
                crc = (uint8_t)(crc << 1);
            }
        }
    }
    return crc;
}

static void fill_neutral(volatile uint8_t *buf)
{
    uint8_t i;
    for (i = 0U; i < SPI_FRAME_SIZE; i++)
    {
        buf[i] = 0U;
    }
    buf[0]  = SPI_SYNC_BYTE;
    buf[1]  = 0U;
    buf[8]  = (uint8_t)(1500U & 0xFFU);
    buf[9]  = (uint8_t)(1500U >> 8);
    buf[15] = 0U;
}

void spi_init(void)
{
    rcc_apb2enr |= gpiob_clock_enable;
    rcc_apb1enr |= spi2_clock_enable;

    /* PB12/13/15 floating input, PB14 AF push-pull (MISO). */
    gpiob_crh &= ~(0xFFFFU << 16);
    gpiob_crh |=  (0x4B44U << 16);

    spi2_cr1 = 0U;
    spi2_cr2 = 0U;

    (void)spi2_dr;
    (void)spi2_sr;

    active_buffer  = buffer_a;
    pending_buffer = buffer_b;
    fill_neutral(active_buffer);
    fill_neutral(pending_buffer);
    pending_ready = 0U;
    tx_index = 0U;
    frame_seq = 0U;

    /* Preload first byte so master gets byte 0 on first poll. */
    *(volatile uint8_t *)&spi2_dr = active_buffer[0];
    tx_index = 1U;

    spi2_cr2 = spi_rxne_interrupt;
    nvic_iser1 = spi2_irq_enable;
    spi2_cr1 = spi_enable;
}

void spi_set_telemetry(uint16_t sensor1, uint16_t sensor2, uint16_t sensor3,
                       uint16_t servo_us, uint8_t direction, uint8_t status)
{
    uint8_t tmp[SPI_FRAME_SIZE];
    uint32_t saved;
    uint8_t i;

    tmp[0]  = SPI_SYNC_BYTE;
    tmp[1]  = frame_seq++;
    tmp[2]  = (uint8_t)(sensor1 & 0xFFU);
    tmp[3]  = (uint8_t)(sensor1 >> 8);
    tmp[4]  = (uint8_t)(sensor2 & 0xFFU);
    tmp[5]  = (uint8_t)(sensor2 >> 8);
    tmp[6]  = (uint8_t)(sensor3 & 0xFFU);
    tmp[7]  = (uint8_t)(sensor3 >> 8);
    tmp[8]  = (uint8_t)(servo_us & 0xFFU);
    tmp[9]  = (uint8_t)(servo_us >> 8);
    tmp[10] = direction;
    tmp[11] = status;
    tmp[12] = 0U;
    tmp[13] = 0U;
    tmp[14] = 0U;
    tmp[15] = crc8(tmp, 15U);

    saved = primask_reg;
    primask_reg = 1U;
    for (i = 0U; i < SPI_FRAME_SIZE; i++)
    {
        pending_buffer[i] = tmp[i];
    }
    pending_ready = 1U;
    primask_reg = saved;
}

void SPI2_IRQHandler(void)
{
    uint32_t status = spi2_sr;

    if ((status & spi_rx_ready) != 0U)
    {
        (void)*(volatile uint8_t *)&spi2_dr;

        if (tx_index >= SPI_FRAME_SIZE)
        {
            tx_index = 0U;
            if (pending_ready != 0U)
            {
                volatile uint8_t *tmp = active_buffer;
                active_buffer = pending_buffer;
                pending_buffer = tmp;
                pending_ready = 0U;
            }
        }

        *(volatile uint8_t *)&spi2_dr = active_buffer[tx_index];
        tx_index++;
    }

    if ((status & spi_overrun) != 0U)
    {
        (void)spi2_dr;
        (void)spi2_sr;
    }
}