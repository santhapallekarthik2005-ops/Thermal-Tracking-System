#ifndef SAFETY_H
#define SAFETY_H

#include <stdint.h>

// Fault codes used by the safety module.
#define safety_ok 0U
#define safety_sensor_error 1U
#define safety_spi_error 4U

// Start the safety checks.
void safety_init(void);

// Check power and sensor status.
uint8_t safety_check(uint8_t sensor_read_ok);

// Return 1 when tracking is allowed.
uint8_t safety_can_track(void);

// Read the current fault code.
uint8_t safety_get_fault(void);

// Clear a fault after checking its cause.
void safety_clear_fault(void);

#endif
