
#include "app_tasks.h"
#include "sensor.h"

#include "FreeRTOS.h"
#include "task.h"

// Store the latest sensor readings for debugger inspection
volatile uint16_t sensor_1_value = 0U;
volatile uint16_t sensor_2_value = 0U;
volatile uint16_t sensor_3_value = 0U;

// 1 means the latest complete sample succeeded
// 0 means the latest sample failed
volatile uint8_t sensor_read_status = 0U;

// Read all three sensors every 10 milliseconds
static void SensorTask(void *argument)
{
    SensorData data;

    // This task does not use any input argument
    (void)argument;

    // Keep reading the sensors
    for (;;)
    {
        // Read all three sensors
        if (sensors_read_all(&data) != 0U)
        {
            // Save the readings for debugger inspection
            sensor_1_value = data.value[0];
            sensor_2_value = data.value[1];
            sensor_3_value = data.value[2];

            // Mark the complete sample as successful
            sensor_read_status = 1U;
        }
        else
        {
            // Mark the sample as failed
            sensor_read_status = 0U;
        }

        // Wait 10 milliseconds before the next sample
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}

// Create the sensor task
void AppTasks_Init(void)
{
    // Create the task
    xTaskCreate(
        SensorTask,
        "SensorTask",
        128,
        NULL,
        3,
        NULL
    );
}

