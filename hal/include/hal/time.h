/* Time. */
#ifndef HAL_TIME_H
#define HAL_TIME_H

#include "platform.h"

HAL_BEGIN_C

/* Milliseconds since the first call of any HAL time function. */
uint32_t hal_ticks_ms(void);

/* The same clock in microseconds. */
uint64_t hal_ticks_us(void);

/* Give the CPU to other processes for at least the given time. */
void hal_sleep_ms(uint32_t ms);

HAL_END_C

#endif
