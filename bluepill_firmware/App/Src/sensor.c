
#include "sensor.h"
#include "stm32f103xb.h"

// ADC channels used by the three sensors
#define SENSOR_1_CHANNEL 0U
#define SENSOR_2_CHANNEL 1U
#define SENSOR_3_CHANNEL 2U

// Wait for the ADC calibration to finish
static uint8_t ADC_Calibrate(void)
{
    uint32_t timeout = sensor_timeout;

    // Start ADC calibration
    ADC1->CR2 |= ADC_CR2_CAL;

    // Wait for calibration or timeout
    while ((ADC1->CR2 & ADC_CR2_CAL) != 0U)
    {
        if (timeout == 0U)
        {
            return 0U;
        }

        timeout--;
    }

    return 1U;
}

// Initialize GPIO and ADC
uint8_t sensors_init(void)
{
    uint32_t timeout = sensor_timeout;

    // Enable GPIOA and ADC1 clocks
    RCC->APB2ENR |= RCC_APB2ENR_IOPAEN |
                    RCC_APB2ENR_ADC1EN;

    // Set PA0, PA1 and PA2 as analog inputs
    GPIOA->CRL &= ~((0xFU << 0) |
                    (0xFU << 4) |
                    (0xFU << 8));

    // ADC clock = PCLK2 / 2
    // With an 8 MHz PCLK2, ADC clock is 4 MHz
    RCC->CFGR &= ~RCC_CFGR_ADCPRE;

    // Reset ADC configuration
    ADC1->CR1 = 0U;
    ADC1->CR2 = 0U;

   // Select software trigger for regular conversions
    ADC1->CR2 &= ~ADC_CR2_EXTSEL;
    ADC1->CR2 |= (7U << 17);

    // Enable external trigger for regular conversions
    ADC1->CR2 |= ADC_CR2_EXTTRIG;

    // Set sampling time to 239.5 ADC cycles
    ADC1->SMPR2 &= ~((7U << 0) |
                     (7U << 3) |
                     (7U << 6));

    ADC1->SMPR2 |=  ((7U << 0) |
                     (7U << 3) |
                     (7U << 6));

    // Turn on the ADC
    ADC1->CR2 |= ADC_CR2_ADON;

    // Wait a short time for the ADC to power up
    while (timeout > 0U)
    {
        timeout--;
    }

    // Calibrate the ADC
    if (ADC_Calibrate() == 0U)
    {
        return 0U;
    }

    return 1U;
}

// Read one sensor
uint8_t sensor_read(uint8_t sensor_number, uint16_t *value)
{
    uint32_t timeout = sensor_timeout;
    uint8_t channel;

    // Check the input arguments
    if ((sensor_number >= sensor_count) || (value == 0))
    {
        return 0U;
    }

    // Select the ADC channel
    if (sensor_number == 0U)
    {
        channel = SENSOR_1_CHANNEL;
    }
    else if (sensor_number == 1U)
    {
        channel = SENSOR_2_CHANNEL;
    }
    else
    {
        channel = SENSOR_3_CHANNEL;
    }

    // Select one regular conversion
    ADC1->SQR1 = 0U;
    ADC1->SQR2 = 0U;
    ADC1->SQR3 = channel;

    // Clear the previous conversion flag
    ADC1->SR = 0U;

    // Start conversion using software trigger
    ADC1->CR2 |= ADC_CR2_ADON;
    ADC1->CR2 |= ADC_CR2_SWSTART;

    // Wait for conversion to finish
    while ((ADC1->SR & ADC_SR_EOC) == 0U)
    {
        if (timeout == 0U)
        {
            return 0U;
        }

        timeout--;
    }

    // Return the 12-bit ADC reading
    *value = (uint16_t)(ADC1->DR & sensor_max_value);

    return 1U;
}

// Read all three sensors
uint8_t sensors_read_all(SensorData *data)
{
    if (data == 0)
    {
        return 0U;
    }

    if (sensor_read(0U, &data->value[0]) == 0U)
    {
        return 0U;
    }

    if (sensor_read(1U, &data->value[1]) == 0U)
    {
        return 0U;
    }

    if (sensor_read(2U, &data->value[2]) == 0U)
    {
        return 0U;
    }

    return 1U;
}

