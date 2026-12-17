
#ifndef SENSOR_H
#define SENSOR_H

#include <stdint.h>

// Number of flame sensors connected to the board.
#define sensor_count 3U

// Highest value returned by the 12-bit ADC.
#define sensor_max_value 4095U

// Maximum number of loop checks before a sensor operation times out.
#define sensor_timeout 100000U

// Store the readings from all three flame sensors.
typedef struct
{
    uint16_t value[sensor_count];
} SensorData;

// Set up the ADC and the pins used by the flame sensors.
uint8_t sensors_init(void);

// Read the ADC value from one sensor.
// sensor_number selects the sensor.
// value stores the reading returned by the function.
uint8_t sensor_read(uint8_t sensor_number, uint16_t *value);

// Read all three sensors and store their values in SensorData.
uint8_t sensors_read_all(SensorData *data);

#endif
