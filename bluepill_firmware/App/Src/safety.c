#include "safety.h"


// Store a latched power fault.
static uint8_t current_fault = safety_ok;

void safety_init(void)
{
// Clear the software fault during startup.
    current_fault = safety_ok;
}

uint8_t safety_check(uint8_t sensor_read_ok)
{

    // Keep a power fault latched until deliberately cleared.
    if (current_fault != safety_ok)
    {
        return current_fault;
    }

    // Report a failed sensor read without permanently latching it.
    if (sensor_read_ok == 0U)
    {
        return safety_sensor_error;
    }

    // No fault was found.
    return safety_ok;
}

uint8_t safety_can_track(void)
{
    // Tracking is allowed only when no latched fault is active.
    return (current_fault == safety_ok) ? 1U : 0U;
}

uint8_t safety_get_fault(void)
{
    // Return the current latched fault.
    return current_fault;
}

void safety_clear_fault(void)
{
    // Only clear the fault when the caller has checked the cause.
    current_fault = safety_ok;
}
