/* HAL file functions for POSIX systems. Only functions that IRIX 6.5 has. */
#include <dirent.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <sys/types.h>
#include <time.h>
#include <unistd.h>

#include "hal/file.h"
#include "../common/wildcard.h"

#ifndef PATH_MAX
#define PATH_MAX 1024
#endif

/* Copy a path and turn DOS separators into '/'. Returns 0 if it does not fit. */
static int Copy_Path(char *result, const char *path, size_t size)
{
	size_t i;

	for (i = 0; path[i]; i++) {
		if (i + 1 >= size) {
			return 0;
		}
		result[i] = (char)(path[i] == '\\' ? '/' : path[i]);
	}
	result[i] = '\0';
	return 1;
}

/*
** The names in one directory. The game looks for many files that do not exist,
** so the last directory is kept as long as it does not change.
*/
static struct {
	char *path;
	time_t modified;
	time_t read;			/* when the names were read */
	dev_t device;
	ino_t inode;
	char **names;
	size_t count;
} Listing;

static void Free_Listing(void)
{
	size_t i;

	for (i = 0; i < Listing.count; i++) {
		free(Listing.names[i]);
	}
	free(Listing.names);
	free(Listing.path);
	memset(&Listing, 0, sizeof(Listing));
}

static int Read_Listing(const char *path)
{
	struct stat info;
	struct dirent *entry;
	size_t room = 0;
	DIR *directory;

	if (stat(path, &info) != 0) {
		return 0;
	}
	/*
	** Time stamps have a resolution of a second on some systems. Names that were
	** read right after a change may therefore be incomplete.
	*/
	if (Listing.path && strcmp(Listing.path, path) == 0 && Listing.modified == info.st_mtime
			&& Listing.device == info.st_dev && Listing.inode == info.st_ino
			&& Listing.read > info.st_mtime + 1) {
		return 1;
	}
	Free_Listing();

	directory = opendir(path);
	if (!directory) {
		return 0;
	}
	Listing.path = strdup(path);
	Listing.modified = info.st_mtime;
	Listing.read = time(NULL);
	Listing.device = info.st_dev;
	Listing.inode = info.st_ino;
	while ((entry = readdir(directory)) != NULL) {
		char *name;

		if (Listing.count == room) {
			char **names;

			room = room ? room * 2 : 64;
			names = (char **)realloc(Listing.names, room * sizeof(char *));
			if (!names) {
				break;
			}
			Listing.names = names;
		}
		name = strdup(entry->d_name);
		if (!name) {
			break;
		}
		Listing.names[Listing.count++] = name;
	}
	closedir(directory);
	return Listing.path != NULL;
}

int hal_file_resolve(const char *name, char *result, size_t size)
{
	struct stat info;
	char *part;

	if (!Copy_Path(result, name, size)) {
		if (size) {
			result[0] = '\0';
		}
		return 0;
	}
	if (stat(result, &info) == 0) {
		return 1;
	}

	/* Correct the parts one by one, from left to right. */
	part = result;
	while (*part) {
		char directory[PATH_MAX];
		char *end;
		char separator;
		size_t length, i;
		int exists;

		while (*part == '/') {
			part++;
		}
		if (!*part) {
			break;
		}
		end = strchr(part, '/');
		if (!end) {
			end = part + strlen(part);
		}
		separator = *end;
		*end = '\0';

		exists = stat(result, &info) == 0;
		if (!exists) {
			length = (size_t)(part - result);
			if (length >= sizeof(directory)) {
				length = 0;
			}
			memcpy(directory, result, length);
			directory[length] = '\0';

			if (Read_Listing(length ? directory : ".")) {
				for (i = 0; i < Listing.count; i++) {
					if (hal_same_name(Listing.names[i], part)) {
						/* Same length, so it fits. */
						memcpy(part, Listing.names[i], (size_t)(end - part));
						exists = 1;
						break;
					}
				}
			}
		}
		*end = separator;
		if (!exists) {
			Copy_Path(result, name, size);
			return 0;
		}
		part = end;
	}
	return stat(result, &info) == 0;
}

struct HalFind {
	DIR *directory;
	char path[PATH_MAX];		/* with the final separator, or empty */
	char pattern[256];
};

HalFind *hal_find_first(const char *pattern, HalFileInfo *info)
{
	HalFind *find = (HalFind *)calloc(1, sizeof(HalFind));
	char full[PATH_MAX];
	char *last;

	if (!find) {
		return NULL;
	}
	if (!Copy_Path(full, pattern, sizeof(full))) {
		free(find);
		return NULL;
	}
	last = strrchr(full, '/');
	last = last ? last + 1 : full;
	if (strlen(last) >= sizeof(find->pattern)) {
		free(find);
		return NULL;
	}
	strcpy(find->pattern, last);
	*last = '\0';
	hal_file_resolve(full, find->path, sizeof(find->path));

	find->directory = opendir(find->path[0] ? find->path : ".");
	if (!find->directory) {
		free(find);
		return NULL;
	}
	if (!hal_find_next(find, info)) {
		hal_find_close(find);
		return NULL;
	}
	return find;
}

int hal_find_next(HalFind *find, HalFileInfo *info)
{
	struct dirent *entry;

	while ((entry = readdir(find->directory)) != NULL) {
		struct stat status;

		if (!hal_wildcard_match(find->pattern, entry->d_name)
				|| strlen(find->path) + strlen(entry->d_name) >= sizeof(info->name)) {
			continue;
		}
		strcpy(info->name, find->path);
		strcat(info->name, entry->d_name);
		if (stat(info->name, &status) != 0 || !S_ISREG(status.st_mode)) {
			continue;
		}
		info->modified = (int64_t)status.st_mtime;
		return 1;
	}
	return 0;
}

void hal_find_close(HalFind *find)
{
	if (find) {
		closedir(find->directory);
		free(find);
	}
}

int hal_file_delete(const char *name)
{
	return unlink(name) == 0;
}

int hal_program_directory(const char *argv0, char *result, size_t size)
{
	const char *end = argv0 ? strrchr(argv0, '/') : NULL;
	size_t length;

	/* Started through PATH: argv[0] has no directory. */
	if (!end) {
#ifdef __linux__
		ssize_t got = readlink("/proc/self/exe", result, size - 1);
		if (got > 0) {
			char *slash;

			result[got] = '\0';
			slash = strrchr(result, '/');
			if (slash && slash != result) {
				*slash = '\0';
				return 1;
			}
		}
#endif
		if (size < 2) {
			return 0;
		}
		strcpy(result, ".");
		return 1;
	}
	length = (size_t)(end - argv0);
	if (length == 0) {
		length = 1;		/* the root directory */
	}
	if (length >= size) {
		return 0;
	}
	memcpy(result, argv0, length);
	result[length] = '\0';
	return 1;
}

int hal_change_directory(const char *path)
{
	return chdir(path) == 0;
}

uint64_t hal_disk_free(void)
{
	struct statvfs info;

	if (statvfs(".", &info) != 0) {
		return 0;
	}
	return (uint64_t)info.f_bavail * (uint64_t)info.f_frsize;
}
