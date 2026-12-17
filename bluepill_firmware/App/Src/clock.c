
#include "clock.h"
#include "stm32f103xb.h"

// The system clock runs at 8 MHz using the internal HSI oscillator
#define SYSTEM_CLOCK_HZ 8000000U

void clock_init(void)
{
    // Enable the internal high-speed oscillator
    RCC->CR |= RCC_CR_HSION;

    // Wait until the internal oscillator is ready
    while ((RCC->CR & RCC_CR_HSIRDY) == 0U)
    {
    }

    // Select HSI as the system clock source
    RCC->CFGR &= ~RCC_CFGR_SW;

    // Wait until HSI becomes the active system clock
    while ((RCC->CFGR & RCC_CFGR_SWS) != RCC_CFGR_SWS_HSI)
    {
    }

    // Set the AHB, APB1 and APB2 prescalers to divide by 1
    // This allows the buses to run at the system clock frequency
    RCC->CFGR &= ~(RCC_CFGR_HPRE |
                   RCC_CFGR_PPRE1 |
                   RCC_CFGR_PPRE2);

    // Update the CMSIS variable with the current clock frequency
    SystemCoreClockUpdate();
}

uint32_t Clock_GetFrequency(void)
{
    // Return the configured system clock frequency
    return SYSTEM_CLOCK_HZ;
}

