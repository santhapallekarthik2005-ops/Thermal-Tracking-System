#ifndef SENSOR_PROCESSING_H
#define SENSOR_PROCESSING_H

#include <stdint.h>
#include "sensor.h"

// Number of readings to take for average
#define filter_size 4U

// ADC value above this means no flame for now
#define no_flame_value 3800U

// Difference needed to guess the direction
#define direction_limit 250U

// Different flame directions
#define no_flame 0U
#define top_side 1U
#define right_side 2U
#define left_side 3U
#define unknown_side 4U

// Store filtered sensor values and direction
typedef struct
{
    uint16_t value[sensor_count];
    uint16_t response[sensor_count];
    uint8_t direction;
} SensorResult;

// Start the sensor processing
void filter_init(void);

// Filter values and find the possible direction
void filter_update(const SensorData *raw,
                          SensorResult *result);

#endif // SENSOR_PROCESSING_H
