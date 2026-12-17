#include "main.h"
#include "spi_master.h"
#include "system_monitor.h"
#include "linux_uart.h"

#include <stdint.h>

void SystemClock_Config(void);
void Error_Handler(void);

#define SPI_POLL_INTERVAL_MS 10U
#define LED_INTERVAL_MS      500U
#define UART_INTERVAL_MS     1000U

static void Heartbeat_LED_Init(void)
{
    GPIO_InitTypeDef gpio = {0};

    __HAL_RCC_GPIOC_CLK_ENABLE();

    gpio.Pin = GPIO_PIN_13;
    gpio.Mode = GPIO_MODE_OUTPUT_PP;
    gpio.Pull = GPIO_NOPULL;
    gpio.Speed = GPIO_SPEED_FREQ_LOW;

    HAL_GPIO_Init(GPIOC, &gpio);

    /* PC13 onboard LED is active-low. */
    HAL_GPIO_WritePin(GPIOC, GPIO_PIN_13, GPIO_PIN_SET);
}

int main(void)
{
    uint32_t last_spi_poll = 0U;
    uint32_t last_led_toggle = 0U;
    uint32_t last_uart_report = 0U;

    uint8_t heartbeat = 0U;
    uint8_t transfer_ok = 0U;

    HAL_Init();
    SystemClock_Config();

    Heartbeat_LED_Init();

    spi_master_init();
    linux_uart_init();
    system_monitor_init();

    while (1)
    {
        uint32_t now = HAL_GetTick();

        /* Poll Blue Pill every 10 milliseconds. */
        if ((uint32_t)(now - last_spi_poll) >= SPI_POLL_INTERVAL_MS)
        {
            last_spi_poll = now;

            transfer_ok = spi_master_poll(&heartbeat);

            system_monitor_spi_result(
                now,
                transfer_ok,
                heartbeat
            );
        }

        /* Toggle PC13 without blocking the application. */
        if ((uint32_t)(now - last_led_toggle) >= LED_INTERVAL_MS)
        {
            last_led_toggle = now;
            HAL_GPIO_TogglePin(GPIOC, GPIO_PIN_13);
        }

        /* Evaluate Blue Pill heartbeat timeout every loop. */
        (void)system_monitor_bluepill_online(now);

        /* Report both MCU statuses to Linux once per second. */
        if ((uint32_t)(now - last_uart_report) >= UART_INTERVAL_MS)
        {
            last_uart_report = now;

            linux_uart_send_status(
                system_monitor_blackpill_online(),
                system_monitor_bluepill_online(now),
                system_monitor_get_counter()
            );

        /* Send one thermal telemetry frame so the Pi gets live values. */
        {
            ThermalFrame thermal;
            spi_master_get_last_frame(&thermal);
            linux_uart_send_thermal(&thermal);
        }
        }
    }
}

void SystemClock_Config(void)
{
    RCC_OscInitTypeDef oscillator = {0};
    RCC_ClkInitTypeDef clock = {0};

    __HAL_RCC_PWR_CLK_ENABLE();

    __HAL_PWR_VOLTAGESCALING_CONFIG(
        PWR_REGULATOR_VOLTAGE_SCALE1
    );

    oscillator.OscillatorType = RCC_OSCILLATORTYPE_HSI;
    oscillator.HSIState = RCC_HSI_ON;
    oscillator.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
    oscillator.PLL.PLLState = RCC_PLL_NONE;

    if (HAL_RCC_OscConfig(&oscillator) != HAL_OK)
    {
        Error_Handler();
    }

    clock.ClockType =
        RCC_CLOCKTYPE_HCLK |
        RCC_CLOCKTYPE_SYSCLK |
        RCC_CLOCKTYPE_PCLK1 |
        RCC_CLOCKTYPE_PCLK2;

    clock.SYSCLKSource = RCC_SYSCLKSOURCE_HSI;
    clock.AHBCLKDivider = RCC_SYSCLK_DIV1;
    clock.APB1CLKDivider = RCC_HCLK_DIV1;
    clock.APB2CLKDivider = RCC_HCLK_DIV1;

    if (HAL_RCC_ClockConfig(&clock, FLASH_LATENCY_0) != HAL_OK)
    {
        Error_Handler();
    }
}

void Error_Handler(void)
{
    __disable_irq();

    while (1)
    {
    }
}
