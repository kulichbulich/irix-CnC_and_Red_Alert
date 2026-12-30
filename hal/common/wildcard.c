#include <ctype.h>
#include <string.h>

#include "wildcard.h"

static int Lower(char c)
{
	return tolower((unsigned char)c);
}

int hal_same_name(const char *a, const char *b)
{
	while (*a && Lower(*a) == Lower(*b)) {
		a++;
		b++;
	}
	return *a == '\0' && *b == '\0';
}

int hal_wildcard_match(const char *pattern, const char *name)
{
	const char *star = NULL;	/* pattern after the last '*' */
	const char *retry = NULL;	/* where to continue in the name */

	if (strcmp(pattern, "*.*") == 0) {
		return 1;
	}
	while (*name) {
		if (*pattern == '*') {
			star = ++pattern;
			retry = name;
		} else if (*pattern == '?' || (*pattern && Lower(*pattern) == Lower(*name))) {
			pattern++;
			name++;
		} else if (star) {
			pattern = star;
			name = ++retry;
		} else {
			return 0;
		}
	}
	while (*pattern == '*') {
		pattern++;
	}
	return *pattern == '\0';
}
