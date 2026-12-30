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

	// don't index past the end (might happen if expansion files missing)
	if(string >= numstrings)
		return NULL;

	return (((char*)data) + hal_get_le16(table + string * 2));
}
