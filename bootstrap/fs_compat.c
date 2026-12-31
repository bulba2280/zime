#include "flib.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

static char compat_error[256];

static void set_error(const char *path)
{
    snprintf(compat_error, sizeof(compat_error), "%s: %s", path,
             strerror(errno));
}

int file_Exists(const char *path)
{
    struct stat st;
    return path != NULL && stat(path, &st) == 0;
}

char *read_File(const char *path)
{
    if (path == NULL) {
        snprintf(compat_error, sizeof(compat_error), "invalid path");
        return NULL;
    }

    FILE *file = fopen(path, "rb");
    if (file == NULL) {
        set_error(path);
        return NULL;
    }

    if (fseek(file, 0, SEEK_END) != 0) {
        set_error(path);
        fclose(file);
        return NULL;
    }

    long size = ftell(file);
    if (size < 0 || fseek(file, 0, SEEK_SET) != 0) {
        set_error(path);
        fclose(file);
        return NULL;
    }

    char *data = malloc((size_t)size + 1);
    if (data == NULL) {
        snprintf(compat_error, sizeof(compat_error), "%s: out of memory",
                 path);
        fclose(file);
        return NULL;
    }

    size_t read = fread(data, 1, (size_t)size, file);
    fclose(file);
    if (read != (size_t)size) {
        snprintf(compat_error, sizeof(compat_error), "%s: short read", path);
        free(data);
        return NULL;
    }

    data[read] = '\0';
    return data;
}

const char *flib_LastError(void)
{
    return compat_error[0] != '\0' ? compat_error : "unknown error";
}
