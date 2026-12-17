#ifndef SYSTEM_MONITOR_H
#define SYSTEM_MONITOR_H

#include <stdint.h>

void system_monitor_init(void);

void system_monitor_spi_result(
    uint32_t now,
    uint8_t transfer_ok,
    uint8_t heartbeat
);

uint8_t system_monitor_blackpill_online(void);
uint8_t system_monitor_bluepill_online(uint32_t now);
uint8_t system_monitor_get_counter(void);

#endif