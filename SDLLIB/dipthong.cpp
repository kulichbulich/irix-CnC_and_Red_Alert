#include <stdio.h>

#include "dipthong.h"
#include "hal/endian.h"

char *Extract_String(void const *data, int string)
{
	// a table of 16-bit little-endian offsets, one for each string
	unsigned char const *table = (unsigned char const *)data;

	if (!data || string < 0) return(NULL);

	// assume offset of first string is end of index table
	int numstrings = hal_get_le16(table) / 2;

	// The texts of the expansions are missing without EXPAND.MIX and EXPAND2.MIX.
	// The callers use the result without a check, so it must be a string.
	if(string >= numstrings) {
		static char empty[1];
		return empty;
	}

	return (((char*)data) + hal_get_le16(table + string * 2));
}
