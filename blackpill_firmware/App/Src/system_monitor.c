#include "system_monitor.h"

#define BLUE_TIMEOUT_MS       100U
#define BLUE_REQUIRED_STEPS   3U

static uint8_t blue_seen = 0U;
static uint8_t blue_counter = 0U;
static uint8_t blue_online = 0U;
static uint8_t blue_progress = 0U;

static uint32_t last_counter_change = 0U;

void system_monitor_init(void)
{
    blue_seen = 0U;
    blue_counter = 0U;
    blue_online = 0U;
    blue_progress = 0U;
    last_counter_change = 0U;
}

void system_monitor_spi_result(
    uint32_t now,
    uint8_t transfer_ok,
    uint8_t heartbeat)
{
    uint8_t expected;

    if (transfer_ok == 0U)
    {
        return;
    }

    if (blue_seen == 0U)
    {
        blue_counter = heartbeat;
        blue_seen = 1U;
        blue_progress = 0U;
        last_counter_change = now;
        return;
    }

    expected = (uint8_t)(blue_counter + 1U);

    if (heartbeat == expected)
    {
        blue_counter = heartbeat;
        last_counter_change = now;

        if (blue_progress < BLUE_REQUIRED_STEPS)
        {
            blue_progress++;
        }

        if (blue_progress >= BLUE_REQUIRED_STEPS)
        {
            blue_online = 1U;
        }
    }
    else if (heartbeat != blue_counter)
    {
        /* Unexpected jump: restart heartbeat validation. */
        blue_counter = heartbeat;
        blue_progress = 0U;
        blue_online = 0U;
        last_counter_change = now;
    }
}

uint8_t system_monitor_blackpill_online(void)
{
    return 1U;
}

uint8_t system_monitor_bluepill_online(uint32_t now)
{
    if (blue_seen == 0U)
    {
        blue_online = 0U;
        return 0U;
    }

    if ((uint32_t)(now - last_counter_change) > BLUE_TIMEOUT_MS)
    {
        blue_online = 0U;
        blue_progress = 0U;
    }

    return blue_online;
}

uint8_t system_monitor_get_counter(void)
{
    return blue_counter;
}
