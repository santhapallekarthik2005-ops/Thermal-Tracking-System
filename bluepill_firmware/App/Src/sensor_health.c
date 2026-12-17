#include "sensor_health.h"

static uint8_t rail_count[sensor_count];
static uint8_t rail_reported[sensor_count];

void sensor_health_init(void)
{
    uint8_t i;

    for (i = 0U; i < sensor_count; i++)
    {
        rail_count[i] = 0U;
        rail_reported[i] = 0U;
    }
}

uint8_t sensor_health_check(uint8_t sensor_number, uint16_t value)
{
    if (sensor_number >= sensor_count)
    {
        return sensor_health_suspect;
    }

    // Count consecutive readings at either ADC rail.
    if ((value == 0U) || (value == sensor_max_value))
    {
        if (rail_count[sensor_number] < sensor_health_rail_limit)
        {
            rail_count[sensor_number]++;
        }
    }
    else
    {
        // A non-rail reading resets the suspicion.
        rail_count[sensor_number] = 0U;
        rail_reported[sensor_number] = 0U;
    }

    // Report a persistent rail condition only once.
    if ((rail_count[sensor_number] >= sensor_health_rail_limit) &&
        (rail_reported[sensor_number] == 0U))
    {
        rail_reported[sensor_number] = 1U;
        return sensor_health_suspect;
    }

    return sensor_health_ok;
}
