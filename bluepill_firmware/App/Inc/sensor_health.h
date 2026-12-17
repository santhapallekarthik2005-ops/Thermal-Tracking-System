#ifndef SENSOR_HEALTH_H
#define SENSOR_HEALTH_H

#include <stdint.h>
#include "sensor.h"

#define sensor_health_ok 0U
#define sensor_health_suspect 1U
#define sensor_health_rail_limit 50U

void sensor_health_init(void);
uint8_t sensor_health_check(uint8_t sensor_number, uint16_t value);

#endif
