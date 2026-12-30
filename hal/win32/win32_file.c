/* HAL file functions for Windows. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

#include "hal/file.h"

struct HalFind {
	HANDLE handle;
	WIN32_FIND_DATAA data;
	char path[260];
};

/* Skip directories, hidden and system files. */
static int Accept(HalFind *find, HalFileInfo *info)
{
	while (find->data.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM)) {
		if (!FindNextFileA(find->handle, &find->data)) {
			return 0;
		}
	}
	if (strlen(find->path) + strlen(find->data.cFileName) >= sizeof(info->name)) {
		return 0;
	}
	strcpy(info->name, find->path);
	strcat(info->name, find->data.cFileName);
	{
		ULARGE_INTEGER time;
		time.LowPart = find->data.ftLastWriteTime.dwLowDateTime;
		time.HighPart = find->data.ftLastWriteTime.dwHighDateTime;
		info->modified = (int64_t)(time.QuadPart / 10000000ULL) - 11644473600LL;
	}
	return 1;
}

HalFind *hal_find_first(const char *pattern, HalFileInfo *info)
{
	HalFind *find = (HalFind *)calloc(1, sizeof(HalFind));
	const char *last = pattern, *p;

	if (!find) {
		return NULL;
	}
	for (p = pattern; *p; p++) {
		if (*p == '\\' || *p == '/' || *p == ':') {
			last = p + 1;
		}
	}
	if ((size_t)(last - pattern) >= sizeof(find->path)) {
		free(find);
		return NULL;
	}
	memcpy(find->path, pattern, (size_t)(last - pattern));

	find->handle = FindFirstFileA(pattern, &find->data);
	if (find->handle == INVALID_HANDLE_VALUE) {
		free(find);
		return NULL;
	}
	if (!Accept(find, info)) {
		hal_find_close(find);
		return NULL;
	}
	return find;
}

int hal_find_next(HalFind *find, HalFileInfo *info)
{
	return FindNextFileA(find->handle, &find->data) && Accept(find, info);
}

void hal_find_close(HalFind *find)
{
	if (find) {
		FindClose(find->handle);
		free(find);
	}
}

int hal_file_resolve(const char *name, char *result, size_t size)
{
	if (strlen(name) >= size) {
		if (size) {
			result[0] = '\0';
		}
		return 0;
	}
	strcpy(result, name);
	return GetFileAttributesA(name) != INVALID_FILE_ATTRIBUTES;
}

int hal_file_delete(const char *name)
{
	return DeleteFileA(name) != 0;
}

int hal_program_directory(const char *argv0, char *result, size_t size)
{
	DWORD length = GetModuleFileNameA(NULL, result, (DWORD)size);
	char *slash;

	(void)argv0;
	if (length == 0 || length >= size) {
		return 0;
	}
	slash = strrchr(result, '\\');
	if (slash) {
		*slash = '\0';
	}
	return 1;
}

int hal_change_directory(const char *path)
{
	return SetCurrentDirectoryA(path) != 0;
}

uint64_t hal_disk_free(void)
{
	ULARGE_INTEGER space;

	return GetDiskFreeSpaceExA(NULL, &space, NULL, NULL) ? space.QuadPart : 0;
}
