/* Case-insensitive comparison of file names. */
#ifndef HAL_WILDCARD_H
#define HAL_WILDCARD_H

/* The pattern may contain * and ?. "*.*" also matches names without a dot. */
int hal_wildcard_match(const char *pattern, const char *name);
int hal_same_name(const char *a, const char *b);

#endif
