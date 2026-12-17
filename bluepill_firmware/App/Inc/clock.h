#ifndef CLOCK_H
#define CLOCK_H

#include <stdint.h>

// Initialize the system clock
void clock_init(void);

// Return the system clock frequency 
uint32_t Clock_GetFrequency(void);

#endif
