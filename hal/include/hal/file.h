/* The parts of the file system that standard C does not cover. */
#ifndef HAL_FILE_H
#define HAL_FILE_H

#include "platform.h"

HAL_BEGIN_C

typedef struct HalFileInfo {
	char name[260];			/* with the directory of the pattern */
	int64_t modified;		/* seconds since 1970 */
} HalFileInfo;

typedef struct HalFind HalFind;

/*
** List regular files. The pattern may contain * and ? in its last part and is
** compared without regard to case. Returns NULL if nothing matches; otherwise
** info holds the first file.
*/
HalFind *hal_find_first(const char *pattern, HalFileInfo *info);
int hal_find_next(HalFind *find, HalFileInfo *info);
void hal_find_close(HalFind *find);

/*
** Find the real name of a file on a case-sensitive file system. Tries the name
** as it is first. Returns 0 if there is no such file; result then holds a copy
** of the given name.
*/
int hal_file_resolve(const char *name, char *result, size_t size);

/* Deletes exactly this name; pass the result of hal_file_resolve(). */
int hal_file_delete(const char *name);

/* Directory of the running program without a trailing separator. */
int hal_program_directory(const char *argv0, char *result, size_t size);
int hal_change_directory(const char *path);

/* Free bytes for the user in the current directory. */
uint64_t hal_disk_free(void);

HAL_END_C

#endif
