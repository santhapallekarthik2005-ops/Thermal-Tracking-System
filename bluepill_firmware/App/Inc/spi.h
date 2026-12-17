#ifndef SPI_H
#define SPI_H

#include <stdint.h>

#define SPI_FRAME_SIZE 16

void spi_init(void);

void spi_set_telemetry(uint16_t sensor1, uint16_t sensor2, uint16_t sensor3,
                       uint16_t servo_us, uint8_t direction, uint8_t status);

#endif