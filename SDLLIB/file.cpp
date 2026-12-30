#include <stdio.h>
#include <string.h>

#include "hal/file.h"

#include "file.h"

void *IO_Open_File(const char *filename, int mode)
{
    const char *mode_str;

    if(mode == READ)
        mode_str = "rb";
    else if(mode == WRITE)
        mode_str = "wb";
    else if(mode == (READ | WRITE))
        mode_str = "w+b";
    else
        return NULL;

    // The games use upper case for every name. If there is a file with the name
    // in another case, that one is meant, also when writing.
    char real_name[1024];
    if(!hal_file_resolve(filename, real_name, sizeof(real_name)) && mode == READ)
        return NULL;

    return fopen(real_name, mode_str);
}

void IO_Close_File(void *handle)
{
    auto file = (FILE *)handle;
    fclose(file);
}

bool IO_File_Exists(const char *filename)
{
    char real_name[1024];
    return hal_file_resolve(filename, real_name, sizeof(real_name)) != 0;
}

bool IO_Read_File(void *handle, void *buffer, size_t count, size_t &actual_read)
{
    auto file = (FILE *)handle;
    actual_read = fread(buffer, 1, count, file);
    return ferror(file) == 0;
}

bool IO_Write_File(void *handle, const void *buffer, size_t count, size_t &actual_written)
{
    auto file = (FILE *)handle;
    actual_written = fwrite(buffer, 1, count, file);
    return ferror(file) == 0;
}

size_t IO_Seek_File(void *handle, long offset, int origin)
{
    auto file = (FILE *)handle;
    fseek(file, offset, origin);
    return ftell(file);
}

size_t IO_Get_File_Size(void *handle)
{
    auto file = (FILE *)handle;
    long pos = ftell(file);

    fseek(file, 0, SEEK_END);

    long length = ftell(file);

    fseek(file, pos, SEEK_SET);

    return length;
}

bool IO_Delete_File(const char *filename)
{
    char real_name[1024];
    return hal_file_resolve(filename, real_name, sizeof(real_name)) && hal_file_delete(real_name);
}

static bool Set_Result(FindFileState &state, bool found)
{
    if(!found)
    {
        End_Find_File(state);
        return false;
    }

    state.name = state.info.name;
    state.mod_time = (time_t)state.info.modified;
    return true;
}

bool Find_First_File(const char *path_glob, FindFileState &state)
{
    state.find = hal_find_first(path_glob, &state.info);
    return Set_Result(state, state.find != NULL);
}

bool Find_Next_File(FindFileState &state)
{
    return Set_Result(state, state.find && hal_find_next(state.find, &state.info));
}

void End_Find_File(FindFileState &state)
{
    hal_find_close(state.find);
    state.find = NULL;
    state.name = NULL;
}

uint64_t Disk_Space_Available()
{
    return hal_disk_free();
}
