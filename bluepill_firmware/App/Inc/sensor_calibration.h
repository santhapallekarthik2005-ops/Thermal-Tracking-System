#ifndef SENSOR_CALIBRATION_H
#define SENSOR_CALIBRATION_H

#include <stdint.h>

// Number of sensors
#define sensor_count 3

// Sensor response type
typedef enum
{
    RESPONSE_UNKNOWN = 0,
    RESPONSE_INCREASES,
    RESPONSE_DECREASES
} ResponseType;

// Store sensor readings and ranks
typedef struct
{
    uint16_t baseline[sensor_count];
    uint16_t response[sensor_count];
    uint8_t rank[sensor_count];
    uint8_t calibrated;
} SensorData;

// Set sensor response type
void SetResponse(ResponseType type);

// Save readings without flame
void SetBaseline(const uint16_t readings[sensor_count]);

// Update readings and ranks
void UpdateSensors(const uint16_t readings[sensor_count]);

// Get sensor data
void GetSensorData(SensorData *result);

#endif
