#include "sensor_calibration.h"

// Store sensor data
static SensorData data;
static ResponseType response = RESPONSE_UNKNOWN;

// Set response type
void SetResponse(ResponseType type)
{
    response = type;
}

// Save readings without flame
void SetBaseline(const uint16_t readings[sensor_count])
{
    if (readings == 0)
        return;

    for (uint8_t i = 0; i < sensor_count; i++)
    {
        data.baseline[i] = readings[i];
        data.response[i] = 0;
        data.rank[i] = i + 1;
    }

    data.calibrated = 1;
}

// Update sensor readings
void UpdateSensors(const uint16_t readings[sensor_count])
{
    if (readings == 0 || data.calibrated == 0)
        return;

    // Calculate sensor response
    for (uint8_t i = 0; i < sensor_count; i++)
    {
        if (response == RESPONSE_INCREASES &&
            readings[i] > data.baseline[i])
        {
            data.response[i] = readings[i] - data.baseline[i];
        }
        else if (response == RESPONSE_DECREASES &&
                 readings[i] < data.baseline[i])
        {
            data.response[i] = data.baseline[i] - readings[i];
        }
        else
        {
            data.response[i] = 0;
        }

        data.rank[i] = i + 1;
    }

    // Put the sensor with the highest response first
    for (uint8_t i = 0; i < sensor_count - 1; i++)
    {
        for (uint8_t j = i + 1; j < sensor_count; j++)
        {
            uint8_t a = data.rank[i] - 1;
            uint8_t b = data.rank[j] - 1;

            if (data.response[b] > data.response[a])
            {
                uint8_t temp = data.rank[i];
                data.rank[i] = data.rank[j];
                data.rank[j] = temp;
            }
        }
    }
}

// Return sensor data
void GetSensorData(SensorData *result)
{
    if (result == 0)
        return;

    *result = data;
}
