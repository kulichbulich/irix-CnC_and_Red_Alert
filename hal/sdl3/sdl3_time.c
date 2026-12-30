/* HAL time on SDL3. */
#include <SDL3/SDL.h>

#include "hal/time.h"

static Uint64 Start;
static int Started;

uint64_t hal_ticks_us(void)
{
	Uint64 now = SDL_GetTicksNS();

	if (!Started) {
		Started = 1;
		Start = now;
	}
	return (now - Start) / 1000;
}

uint32_t hal_ticks_ms(void)
{
	return (uint32_t)(hal_ticks_us() / 1000);
}

void hal_sleep_ms(uint32_t ms)
{
	SDL_Delay(ms);
}
