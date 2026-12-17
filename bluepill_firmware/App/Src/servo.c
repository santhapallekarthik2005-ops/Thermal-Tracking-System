
#include "servo.h"
#include "stm32f103xb.h"

#define SERVO_ZERO_POSITION    1000U
#define SERVO_CENTER_POSITION  1500U
#define SERVO_RIGHT_POSITION   2000U

static void Servo_SetAll(uint16_t position)
{
    TIM3->CCR1 = position;
    TIM3->CCR2 = position;
    TIM3->CCR3 = position;
}

void servo_init(void)
{
    RCC->APB2ENR |= RCC_APB2ENR_IOPAEN;
    RCC->APB2ENR |= RCC_APB2ENR_IOPBEN;
    RCC->APB1ENR |= RCC_APB1ENR_TIM3EN;

    // Configure PA6 and PA7 as alternate-function push-pull outputs
    GPIOA->CRL &= ~((0xFU << 24U) | (0xFU << 28U));
    GPIOA->CRL |=  ((0xBU << 24U) | (0xBU << 28U));

    // Configure PB0 as alternate-function push-pull output
    GPIOB->CRL &= ~(0xFU << 0U);
    GPIOB->CRL |=  (0xBU << 0U);

    // Configure TIM3 for a 1 MHz counter and 20 ms period
    TIM3->CR1 = 0U;
    TIM3->PSC = 7U;
    TIM3->ARR = 19999U;

    // Configure channel 1 for PWM mode 1
    TIM3->CCMR1 &= ~(7U << 4U);
    TIM3->CCMR1 |=  (6U << 4U);
    TIM3->CCMR1 |=  (1U << 3U);

    // Configure channel 2 for PWM mode 1
    TIM3->CCMR1 &= ~(7U << 12U);
    TIM3->CCMR1 |=  (6U << 12U);
    TIM3->CCMR1 |=  (1U << 11U);

    // Configure channel 3 for PWM mode 1
    TIM3->CCMR2 &= ~(7U << 4U);
    TIM3->CCMR2 |=  (6U << 4U);
    TIM3->CCMR2 |=  (1U << 3U);

    // Enable PWM outputs on channels 1, 2, and 3
    TIM3->CCER &= ~((3U << 0U) | (3U << 4U) | (3U << 8U));
    TIM3->CCER |=  ((1U << 0U) | (1U << 4U) | (1U << 8U));

    Servo_SetAll(SERVO_ZERO_POSITION);

    TIM3->EGR = TIM_EGR_UG;
    TIM3->SR = 0U;
    TIM3->CR1 |= TIM_CR1_ARPE;
    TIM3->CR1 |= TIM_CR1_CEN;
}

void servo_zero(void)
{
    Servo_SetAll(SERVO_ZERO_POSITION);
}

void servo_left(void)
{
    Servo_SetAll(SERVO_ZERO_POSITION);
}

void servo_right(void)
{
    Servo_SetAll(SERVO_RIGHT_POSITION);
}

void servo_center(void)
{
    Servo_SetAll(SERVO_CENTER_POSITION);
}

