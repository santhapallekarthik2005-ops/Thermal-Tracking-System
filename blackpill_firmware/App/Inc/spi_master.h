#ifndef SPI_MASTER_H
#define SPI_MASTER_H

#include <stdint.h>

/*
 * Frame format sent by the Blue Pill over SPI2.
 *
 * Byte  0    : Sync byte, always 0xAA
 * Byte  1    : Sequence number (rolls 0..255)
 * Byte  2-3  : Sensor 1 reading (little-endian)
 * Byte  4-5  : Sensor 2 reading (little-endian)
 * Byte  6-7  : Sensor 3 reading (little-endian)
 * Byte  8-9  : Servo position in microseconds (little-endian)
 * Byte  10   : Direction code (0=none 1=top 2=right 3=left 4=unknown)
 * Byte  11   : Status flags
 * Byte  12-14: Reserved, always zero
 * Byte  15   : CRC-8 over bytes 0-14 (polynomial 0x07)
 */
#define SPI_FRAME_SIZE 16
#define SPI_SYNC_BYTE  0xAA

typedef struct
{
    uint8_t  sequence;
    uint16_t sensor_1;
    uint16_t sensor_2;
    uint16_t sensor_3;
    uint16_t servo_us;
    uint8_t  direction;
    uint8_t  status;
} ThermalFrame;

/* Bring up SPI2 as master, chip-select on PB12. */
void spi_master_init(void);

/* Read one 16-byte frame. Returns 1 on valid frame, 0 otherwise. */
uint8_t spi_master_read_frame(ThermalFrame *frame);

/* Copy the last good frame. Zeroes fields if none received yet. */
void spi_master_get_last_frame(ThermalFrame *frame);

/* Old heartbeat wrapper. Returns 1 if a frame came back, and sets
 * *heartbeat to the frame's sequence number. */
uint8_t spi_master_poll(uint8_t *heartbeat);

#endif