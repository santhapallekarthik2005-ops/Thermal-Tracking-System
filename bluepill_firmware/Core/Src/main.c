#include "main.h"

#include "spi.h"
#include <stdint.h>

#include "sensor.h"
#include "sensor_processing.h"
#include "sensor_health.h"
#include "servo.h"
#include "uart.h"
#include "safety.h"


void SystemClock_Config(void);
/*
 * Blue Pill onboard LED heartbeat.
 * On the usual Blue Pill board, PC13 LED is active-low.
 */
static void Heartbeat_LED_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStruct = {0};

    __HAL_RCC_GPIOC_CLK_ENABLE();

    GPIO_InitStruct.Pin = GPIO_PIN_13;
    GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;

    HAL_GPIO_Init(GPIOC, &GPIO_InitStruct);

    /* LED off initially: PC13 high. */
    HAL_GPIO_WritePin(GPIOC, GPIO_PIN_13, GPIO_PIN_SET);
}

static void Heartbeat_LED_Update(void)
{
    static uint32_t last_toggle_ms = 0U;
    uint32_t now = HAL_GetTick();

    if ((uint32_t)(now - last_toggle_ms) >= 500U)
    {
        last_toggle_ms = now;
        HAL_GPIO_TogglePin(GPIOC, GPIO_PIN_13);
    }
}

int main(void)
{
    SensorData raw;
    SensorResult result;

    uint8_t status;
    uint8_t sensor_errors = 0U;
    uint8_t debug_count = 0U;

    // Initialize the STM32 HAL and configure the 8 MHz HSI clock.
    HAL_Init();
    SystemClock_Config();
    Heartbeat_LED_Init();
    spi_init();

    // Start communication and initialize safety monitoring.
    uart_init();
    safety_init();

    

    // Initialize PWM and confirm UART output before sensor startup.
    servo_init();
    servo_center();

    uart_print("\r\nBOOT: UART OK\r\n");
    uart_print("SERVO TEST: LEFT\r\n");
    servo_left();
    HAL_Delay(700U);

    uart_print("SERVO TEST: CENTER\r\n");
    servo_center();
    HAL_Delay(700U);

    uart_print("SERVO TEST: RIGHT\r\n");
    servo_right();
    HAL_Delay(700U);

    uart_print("SERVO TEST: CENTER\r\n");
    servo_center();
    HAL_Delay(300U);

    // Reset filter history and sensor health counters.
    filter_init();
    sensor_health_init();

    // Retry sensor initialization until all sensors are ready.
    status = sensors_init();

    while (status == 0U)
    {
        servo_center();
        uart_print("SENSOR START FAILED - RETRYING\r\n");
        HAL_Delay(500U);

        status = sensors_init();
    }

    uart_print("Flame tracking started\r\n");

    while (1)
    {
        // Read all sensors, then check for power and sensor faults.
        status = sensors_read_all(&raw);
        status = safety_check(status);

        // Recover from sensor read failures without moving the servo.
        if (status == safety_sensor_error)
        {
            servo_center();

            if (sensor_errors < 3U)
            {
                sensor_errors++;
            }

            if (sensor_errors >= 3U)
            {
                uart_print("SENSOR ERROR - REINITIALIZING\r\n");
                status = sensors_init();
                sensor_errors = 0U;

                if (status != 0U)
                {
                    filter_init();
                    sensor_health_init();
                    uart_print("SENSOR RECOVERED\r\n");
                }
                else
                {
                    uart_print("SENSOR INIT FAILED - WILL RETRY\r\n");
                }
            }

            Heartbeat_LED_Update();
        HAL_Delay(20U);
            continue;
        }

        sensor_errors = 0U;

        // Report sensors that remain at an ADC rail value.
        {
            uint8_t i;

            for (i = 0U; i < sensor_count; i++)
            {
                if (sensor_health_check(i, raw.value[i]) ==
                    sensor_health_suspect)
                {
                    if (i == 0U)
                    {
                        uart_print("SENSOR 1 RAIL SUSPECT\r\n");
                    }
                    else if (i == 1U)
                    {
                        uart_print("SENSOR 2 RAIL SUSPECT\r\n");
                    }
                    else
                    {
                        uart_print("SENSOR 3 RAIL SUSPECT\r\n");
                    }
                }
            }
        }

        // Filter the readings and estimate the flame direction.
        filter_update(&raw, &result);

        // Send sensor values periodically instead of on every loop.
        debug_count++;

        if (debug_count >= 4U)
        {
            UART_SendSensorData(
                result.value[0],
                result.value[1],
                result.value[2]);

            debug_count = 0U;
        }

        // Point the servo according to the detected direction.
        if (result.direction == no_flame)
        {
            servo_center();
            uart_print("NO FLAME\r\n");
        }
        else if (result.direction == left_side)
        {
            servo_left();
            uart_print("FLAME LEFT\r\n");
        }
        else if (result.direction == right_side)
        {
            servo_right();
            uart_print("FLAME RIGHT\r\n");
        }
        else if (result.direction == top_side)
        {
            servo_center();
            uart_print("FLAME TOP\r\n");
        }
        else
        {
            servo_center();
            uart_print("DIRECTION UNKNOWN\r\n");
        }


        /* Feed the SPI telemetry frame with the latest sample. */
        {
            uint16_t servo_pos;
            uint8_t dir_code;
            uint8_t flags;

            switch (result.direction)
            {
                case left_side:  servo_pos = 1000U; dir_code = 3U; break;
                case right_side: servo_pos = 2000U; dir_code = 2U; break;
                case top_side:   servo_pos = 1500U; dir_code = 1U; break;
                case no_flame:   servo_pos = 1500U; dir_code = 0U; break;
                default:         servo_pos = 1500U; dir_code = 4U; break;
            }

            flags = 0x07U;
            if (safety_can_track()) { flags |= 0x08U; }
            if ((result.direction != no_flame) &&
                (result.direction != unknown_side))
            {
                flags |= 0x10U;
            }

            spi_set_telemetry(
                result.value[0], result.value[1], result.value[2],
                servo_pos, dir_code, flags);
        }
        // Limit the loop rate and give other interrupt activity time to run.
        Heartbeat_LED_Update();
        HAL_Delay(20U);
    }
}

void SystemClock_Config(void)
{
    RCC_OscInitTypeDef RCC_OscInitStruct = {0};
    RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

    // Use the internal 8 MHz HSI oscillator without a PLL.
    RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSI;
    RCC_OscInitStruct.HSIState = RCC_HSI_ON;
    RCC_OscInitStruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
    RCC_OscInitStruct.PLL.PLLState = RCC_PLL_NONE;

    if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
    {
        Error_Handler();
    }

    // Keep SYSCLK, HCLK, PCLK1, and PCLK2 at 8 MHz.
    RCC_ClkInitStruct.ClockType =
        RCC_CLOCKTYPE_HCLK |
        RCC_CLOCKTYPE_SYSCLK |
        RCC_CLOCKTYPE_PCLK1 |
        RCC_CLOCKTYPE_PCLK2;

    RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_HSI;
    RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
    RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV1;
    RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

    if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_0) != HAL_OK)
    {
        Error_Handler();
    }
}

void Error_Handler(void)
{
    // Disable interrupts and stop if HAL clock configuration fails.
    __disable_irq();

    while (1)
    {
    }
}
