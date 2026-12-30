/* HAL time on SDL2. */
#include <SDL.h>

#include "hal/time.h"

static Uint64 StartCounter;

uint64_t hal_ticks_us(void)
{
	Uint64 now = SDL_GetPerformanceCounter();
	Uint64 frequency = SDL_GetPerformanceFrequency();

	if (!StartCounter) {
		StartCounter = now;
	}
	now -= StartCounter;

	/* Split the calculation, because now * 1000000 would overflow after hours. */
	return (now / frequency) * 1000000 + (now % frequency) * 1000000 / frequency;
}

uint32_t hal_ticks_ms(void)
{
	return (uint32_t)(hal_ticks_us() / 1000);
}

void hal_sleep_ms(uint32_t ms)
{
	SDL_Delay(ms);
}
