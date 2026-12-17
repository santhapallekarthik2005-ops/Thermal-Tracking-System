#include "spi_master.h"
#include <stdint.h>

/* ============================================================
 *  SPI2 MASTER ? BARE METAL (NO HAL)
 *
 *  This file talks directly to the STM32F411 hardware
 *  registers. No HAL_SPI_Init, no HAL_GPIO_Init, no HAL
 *  functions at all in this file. Every write below goes
 *  straight to the chip.
 *
 *  The Blue Pill sends 16-byte frames (see spi_master.h).
 *  This code clocks 16 bytes, checks the sync byte, checks
 *  the CRC, and copies the fields out.
 *
 *  Reference: STM32F411 reference manual RM0383,
 *  chapters 6 (RCC), 8 (GPIO), and 27 (SPI).
 * ============================================================ */

/* --- Where the RCC registers live --- */
#define RCC_BASE        0x40023800UL
#define RCC_AHB1ENR     (*(volatile uint32_t *)(RCC_BASE + 0x30UL))
#define RCC_APB1ENR     (*(volatile uint32_t *)(RCC_BASE + 0x40UL))

/* AHB1ENR bit 1 turns on the clock for GPIOB */
#define RCC_AHB1ENR_GPIOBEN  (1UL << 1)
/* APB1ENR bit 14 turns on the clock for SPI2 */
#define RCC_APB1ENR_SPI2EN   (1UL << 14)

/* --- Where the GPIOB registers live --- */
#define GPIOB_BASE      0x40020400UL
#define GPIOB_MODER     (*(volatile uint32_t *)(GPIOB_BASE + 0x00UL))
#define GPIOB_OTYPER    (*(volatile uint32_t *)(GPIOB_BASE + 0x04UL))
#define GPIOB_OSPEEDR   (*(volatile uint32_t *)(GPIOB_BASE + 0x08UL))
#define GPIOB_PUPDR     (*(volatile uint32_t *)(GPIOB_BASE + 0x0CUL))
#define GPIOB_BSRR      (*(volatile uint32_t *)(GPIOB_BASE + 0x18UL))
#define GPIOB_AFRH      (*(volatile uint32_t *)(GPIOB_BASE + 0x24UL))

/* --- Where the SPI2 registers live --- */
#define SPI2_BASE       0x40003800UL
#define SPI2_CR1        (*(volatile uint32_t *)(SPI2_BASE + 0x00UL))
#define SPI2_CR2        (*(volatile uint32_t *)(SPI2_BASE + 0x04UL))
#define SPI2_SR         (*(volatile uint32_t *)(SPI2_BASE + 0x08UL))
#define SPI2_DR         (*(volatile uint32_t *)(SPI2_BASE + 0x0CUL))

/* --- Bits inside SPI2_CR1 we care about --- */
#define SPI_CR1_CPOL    (1UL << 1)      /* clock idle low = mode 0 */
#define SPI_CR1_CPHA    (1UL << 0)      /* first edge = mode 0 */
#define SPI_CR1_MSTR    (1UL << 2)      /* master mode */
#define SPI_CR1_SPE     (1UL << 6)      /* SPI enable */
#define SPI_CR1_SSI     (1UL << 8)      /* software slave select = 1 */
#define SPI_CR1_SSM     (1UL << 9)      /* software slave select mode */
#define SPI_CR1_BR_DIV128 (6UL << 3)    /* BR=110, clock = PCLK/128 */

/* --- Bits inside SPI2_SR we care about --- */
#define SPI_SR_RXNE     (1UL << 0)      /* receive buffer not empty */
#define SPI_SR_TXE      (1UL << 1)      /* transmit buffer empty */
#define SPI_SR_OVR      (1UL << 6)      /* overrun */

/* --- Chip select is PB12 --- */
#define CS_LOW()   (GPIOB_BSRR = (1UL << (12UL + 16UL)))
#define CS_HIGH()  (GPIOB_BSRR = (1UL << 12UL))

/* Last clean frame. Kept so the UART side can grab it any time
 * without having to ask SPI again. */
static ThermalFrame last_frame;
static uint8_t have_frame = 0U;

/* ------------------------------------------------------------
 *  CRC-8 (poly 0x07)
 *
 *  Same algorithm the Blue Pill uses. Both sides MUST compute
 *  it the same way, or the check will fail every time.
 *
 *  How it works: start with 0. For each byte, XOR it into the
 *  running value, then shift 8 times. Whenever the top bit is
 *  1, XOR in the polynomial 0x07 after the shift. Simple, fast,
 *  catches single-bit and short-burst errors.
 * ------------------------------------------------------------ */
static uint8_t crc8(const uint8_t *data, uint8_t length)
{
    uint8_t crc = 0U;
    uint8_t i;
    uint8_t b;

    for (i = 0U; i < length; i++)
    {
        crc ^= data[i];

        for (b = 0U; b < 8U; b++)
        {
            if ((crc & 0x80U) != 0U)
            {
                crc = (uint8_t)((crc << 1U) ^ 0x07U);
            }
            else
            {
                crc = (uint8_t)(crc << 1U);
            }
        }
    }

    return crc;
}

/* ------------------------------------------------------------
 *  Send and receive one byte over SPI2.
 *
 *  In SPI, every byte you send ALSO clocks in one byte. This is
 *  not like UART. The master says "here is a byte" and at the
 *  same moment the slave says "here is a byte back". Both happen
 *  in the same 8 clock pulses.
 *
 *  So this function writes to DR to send, and reads from DR to
 *  receive. Both are needed. That is why it is called "transfer".
 *
 *  Returns 1 if the byte came back, 0 if the chip seems stuck.
 * ------------------------------------------------------------ */
static uint8_t spi2_xfer_byte(uint8_t out, uint8_t *in)
{
    uint32_t guard;

    /* Wait until the transmit buffer has room for our byte.
     * TXE = "Transmit buffer Empty". When this bit is 1, we are
     * allowed to write the next byte into DR. */
    guard = 100000UL;
    while ((SPI2_SR & SPI_SR_TXE) == 0U)
    {
        if (guard == 0UL)
        {
            return 0U;
        }
        guard--;
    }

    /* Writing DR starts the 8 clock pulses that shift our byte
     * out and shift the reply byte in. */
    SPI2_DR = (uint32_t)out;

    /* Now wait for the reply byte to arrive.
     * RXNE = "Receive buffer Not Empty". When this bit is 1, the
     * reply byte is sitting in DR waiting for us. */
    guard = 100000UL;
    while ((SPI2_SR & SPI_SR_RXNE) == 0U)
    {
        if (guard == 0UL)
        {
            return 0U;
        }
        guard--;
    }

    /* Reading DR clears the RXNE flag and gives us the byte. */
    *in = (uint8_t)SPI2_DR;
    return 1U;
}

/* ------------------------------------------------------------
 *  Bring up SPI2 as master.
 *
 *  Called once at startup, before any transfer.
 *
 *  Steps, in order:
 *    1. Turn on the clocks for GPIOB and SPI2.
 *    2. Configure PB13, PB14, PB15 as SPI2 alternate function.
 *    3. Configure PB12 as a plain output (chip select).
 *    4. Set up SPI2 registers for master, mode 0, /128 clock.
 *    5. Turn SPI2 on.
 * ------------------------------------------------------------ */
void spi_master_init(void)
{
    uint32_t dummy_read;

    /* === STEP 1: turn on the clocks ===
     * The chip is asleep for unused peripherals. We must wake
     * GPIOB and SPI2 before touching their registers, or our
     * writes just disappear into nothing. */
    RCC_AHB1ENR |= RCC_AHB1ENR_GPIOBEN;
    RCC_APB1ENR |= RCC_APB1ENR_SPI2EN;

    /* Some STM32 chips need a read-back delay after enabling a
     * peripheral clock. It costs us nothing, so we always do it. */
    dummy_read = RCC_AHB1ENR;
    (void)dummy_read;

    /* === STEP 2: PB13, PB14, PB15 as SPI2 pins ===
     * In MODER, each pin uses 2 bits: 10 = alternate function.
     * Pin N -> bits (2N) and (2N+1).
     *   PB13 = bits 26,27
     *   PB14 = bits 28,29
     *   PB15 = bits 30,31
     * First clear those bits, then set them to 10. */
    GPIOB_MODER &= ~((3UL << 26) | (3UL << 28) | (3UL << 30));
    GPIOB_MODER |=  ((2UL << 26) | (2UL << 28) | (2UL << 30));

    /* Each alternate function has a number. SPI2 on PB13/14/15
     * is AF5 (check RM0383 table 9). Those pins live in the
     * upper half of the AF register, so we write to AFRH. */
    GPIOB_AFRH &= ~((0xFUL << 20) | (0xFUL << 24) | (0xFUL << 28));
    GPIOB_AFRH |=  ((5UL << 20) | (5UL << 24) | (5UL << 28));

    /* Push-pull output (not open drain). One bit per pin. */
    GPIOB_OTYPER &= ~((1UL << 13) | (1UL << 14) | (1UL << 15));

    /* High speed so the clock edges are clean at 125 kHz. */
    GPIOB_OSPEEDR |= ((2UL << 26) | (2UL << 28) | (2UL << 30));

    /* No pull-ups on the SPI pins. The external hardware drives
     * them, we just listen. */
    GPIOB_PUPDR &= ~((3UL << 26) | (3UL << 28) | (3UL << 30));

    /* === STEP 3: PB12 as chip select ===
     * Plain GPIO output. We pull it low ourselves when we want
     * to talk to the Blue Pill. MODER = 01 (output). */
    GPIOB_MODER &= ~(3UL << 24);
    GPIOB_MODER |=  (1UL << 24);
    GPIOB_OSPEEDR |= (2UL << 24);
    GPIOB_PUPDR &= ~(3UL << 24);

    /* Start with chip select high (Blue Pill NOT selected). */
    CS_HIGH();

    /* === STEP 4: set up SPI2 ===
     * First turn SPI off, so we can change settings safely. */
    SPI2_CR1 = 0U;
    SPI2_CR2 = 0U;

    /* Now program the settings we want:
     *   - MSTR    : master mode
     *   - SSM+SSI : software slave select (so PB12 is plain GPIO)
     *   - BR      : /128 divider -> 16 MHz / 128 = 125 kHz
     *   - CPOL=0  : clock idles low
     *   - CPHA=0  : data sampled on first edge
     *   - DFF=0   : 8-bit data (this is the default, leave at 0)
     *   - LSBFIRST=0 : most significant bit first (default) */
    SPI2_CR1 = SPI_CR1_MSTR
             | SPI_CR1_SSM
             | SPI_CR1_SSI
             | SPI_CR1_BR_DIV128;

    /* === STEP 5: turn SPI on === */
    SPI2_CR1 |= SPI_CR1_SPE;

    /* Clear any junk that may have been sitting in the buffers
     * before we enabled the peripheral. */
    (void)SPI2_DR;
    (void)SPI2_SR;
}

/* ------------------------------------------------------------
 *  Read one 16-byte frame from the Blue Pill.
 *
 *  What we do:
 *    1. Pull CS low (this tells the Blue Pill: "here I come").
 *    2. Clock 16 bytes. The Blue Pill sends its frame back,
 *       one byte per clock.
 *    3. Pull CS high (done).
 *    4. Check the sync byte (0xAA at position 0).
 *    5. Check the CRC (last byte).
 *    6. Copy the fields out.
 *
 *  Returns 1 on a good frame, 0 on any problem.
 * ------------------------------------------------------------ */
uint8_t spi_master_read_frame(ThermalFrame *frame)
{
    uint8_t rx[SPI_FRAME_SIZE];
    uint8_t i;
    uint8_t crc_expected;

    if (frame == 0)
    {
        return 0U;
    }

    /* Select the Blue Pill. */
    CS_LOW();

    /* Clock 16 bytes. We send 0x00 every time; the Blue Pill
     * ignores what we send and just replies with the next byte
     * of its frame. */
    for (i = 0U; i < SPI_FRAME_SIZE; i++)
    {
        if (spi2_xfer_byte(0x00U, &rx[i]) == 0U)
        {
            /* The chip did not respond in time. Bail out. */
            CS_HIGH();
            return 0U;
        }
    }

    /* Deselect. */
    CS_HIGH();

    /* If the SPI peripheral saw an overrun (which should never
     * happen with polling, but let us be defensive), clear it
     * by reading DR then SR. */
    if ((SPI2_SR & SPI_SR_OVR) != 0U)
    {
        (void)SPI2_DR;
        (void)SPI2_SR;
    }

    /* First check: the sync byte. If position 0 is not 0xAA,
     * the bytes are out of alignment or the frame never came. */
    if (rx[0] != (uint8_t)SPI_SYNC_BYTE)
    {
        return 0U;
    }

    /* Second check: the CRC. If the wire picked up noise, the
     * CRC will disagree and we throw the frame away. This is
     * what makes the protocol "safe" - a bad frame is never
     * trusted, it is simply retried on the next poll. */
    crc_expected = crc8(rx, 15U);
    if (rx[15] != crc_expected)
    {
        return 0U;
    }

    /* All checks passed. Unpack the frame. */
    frame->sequence  = rx[1];
    frame->sensor_1  = (uint16_t)rx[2]  | ((uint16_t)rx[3]  << 8);
    frame->sensor_2  = (uint16_t)rx[4]  | ((uint16_t)rx[5]  << 8);
    frame->sensor_3  = (uint16_t)rx[6]  | ((uint16_t)rx[7]  << 8);
    frame->servo_us  = (uint16_t)rx[8]  | ((uint16_t)rx[9]  << 8);
    frame->direction = rx[10];
    frame->status    = rx[11];

    /* Remember it so the UART code can fetch it any time
     * without having to trigger a new transfer. */
    last_frame = *frame;
    have_frame = 1U;

    return 1U;
}

/* ------------------------------------------------------------
 *  Copy the last good frame out.
 *
 *  Used by the UART side: instead of triggering a fresh SPI
 *  transfer every time we want to print a status line, we just
 *  copy the most recent good frame we already received.
 * ------------------------------------------------------------ */
void spi_master_get_last_frame(ThermalFrame *frame)
{
    if (frame == 0)
    {
        return;
    }

    if (have_frame != 0U)
    {
        *frame = last_frame;
    }
    else
    {
        /* Nothing received yet. Zero everything so the caller
         * has something printable. */
        frame->sequence  = 0U;
        frame->sensor_1  = 0U;
        frame->sensor_2  = 0U;
        frame->sensor_3  = 0U;
        frame->servo_us  = 0U;
        frame->direction = 0U;
        frame->status    = 0U;
    }
}

/* ------------------------------------------------------------
 *  Old heartbeat wrapper.
 *
 *  main.c still calls this every 10 ms and passes a pointer
 *  to a heartbeat byte. We keep that contract by handing back
 *  the frame's sequence number. The system monitor sees the
 *  number go up by 1 each frame, so it stays happy without
 *  any change on its side.
 * ------------------------------------------------------------ */
uint8_t spi_master_poll(uint8_t *heartbeat)
{
    ThermalFrame fresh;

    if (heartbeat == 0)
    {
        return 0U;
    }

    if (spi_master_read_frame(&fresh) != 0U)
    {
        *heartbeat = fresh.sequence;
        return 1U;
    }

    return 0U;
}