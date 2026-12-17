#include "sensor_processing.h"

static uint16_t sensor_values[sensor_count][filter_size];
static uint8_t buffer_position = 0U;
static uint8_t reading_count = 0U;

void filter_init(void)
{
    uint8_t i;
    uint8_t j;

    for (i = 0U; i < sensor_count; i++)
    {
        for (j = 0U; j < filter_size; j++)
        {
            sensor_values[i][j] = 0U;
        }
    }

    buffer_position = 0U;
    reading_count = 0U;
}

void filter_update(const SensorData *raw, SensorResult *result)
{
    uint8_t i;
    uint8_t j;
    uint8_t position;
    uint32_t total;
    uint16_t top_response;
    uint16_t right_response;
    uint16_t left_response;

    if ((raw == 0) || (result == 0))
    {
        return;
    }

    // Store the latest sensor readings
    for (i = 0U; i < sensor_count; i++)
    {
        sensor_values[i][buffer_position] = raw->value[i];
    }

    buffer_position++;

    if (buffer_position >= filter_size)
    {
        buffer_position = 0U;
    }

    if (reading_count < filter_size)
    {
        reading_count++;
    }

    // Average the latest readings
    for (i = 0U; i < sensor_count; i++)
    {
        total = 0U;

        for (j = 0U; j < reading_count; j++)
        {
            position = (uint8_t)((buffer_position + filter_size - 1U - j) % filter_size);
            total += sensor_values[i][position];
        }

        result->value[i] = (uint16_t)(total / reading_count);
        result->response[i] = (uint16_t)(sensor_max_value - result->value[i]);
    }

    // Check whether all sensors indicate no flame
    if ((result->value[0] >= no_flame_value) &&
        (result->value[1] >= no_flame_value) &&
        (result->value[2] >= no_flame_value))
    {
        result->direction = no_flame;
        return;
    }

    top_response = result->response[0];
    right_response = result->response[1];
    left_response = result->response[2];

    // Physical right sensor is mapped to top
    if ((right_response > top_response) &&
        (right_response > left_response) &&
        ((uint16_t)(right_response - top_response) >= direction_limit) &&
        ((uint16_t)(right_response - left_response) >= direction_limit))
    {
        result->direction = top_side;
    }
    // Physical left sensor is mapped to right
    else if ((left_response > top_response) &&
             (left_response > right_response) &&
             ((uint16_t)(left_response - top_response) >= direction_limit) &&
             ((uint16_t)(left_response - right_response) >= direction_limit))
    {
        result->direction = right_side;
    }
    // Physical top sensor is mapped to left
    else if ((top_response > right_response) &&
             (top_response > left_response) &&
             ((uint16_t)(top_response - right_response) >= direction_limit) &&
             ((uint16_t)(top_response - left_response) >= direction_limit))
    {
        result->direction = left_side;
    }
    else
    {
        result->direction = unknown_side;
    }
}

