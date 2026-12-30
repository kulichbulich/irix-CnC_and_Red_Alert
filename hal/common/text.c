/* Small helpers that every backend shares. */
#include <stdlib.h>

#include "hal/net.h"

int hal_net_parse_address(const char *text, uint8_t host[4])
{
	int i;

	for (i = 0; i < 4; i++) {
		char *end;
		long value;

		if (*text < '0' || *text > '9') {
			return 0;
		}
		value = strtol(text, &end, 10);
		if (value > 255 || *end != (i < 3 ? '.' : '\0')) {
			return 0;
		}
		host[i] = (uint8_t)value;
		text = end + 1;
	}
	return 1;
}
