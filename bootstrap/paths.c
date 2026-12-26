#define _POSIX_C_SOURCE 200809L

#include "paths.h"
#include "flib.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int has_layout(const char *dir) {
    char path[4096];

    snprintf(path, sizeof(path), "%s/std", dir);
    if (file_Exists(path))
        return 1;

    snprintf(path, sizeof(path), "%s/vendor", dir);
    if (file_Exists(path))
        return 1;

    snprintf(path, sizeof(path), "%s/include", dir);
    return file_Exists(path);
}

int zime_home(char *out, size_t out_size) {
    const char *env = getenv("ZIME_HOME");
    if (env && *env) {
        snprintf(out, out_size, "%s", env);
        return 0;
    }

    char exe[4096];
    ssize_t len = readlink("/proc/self/exe", exe, sizeof(exe) - 1);
    if (len <= 0)
        return -1;
    exe[len] = '\0';

    char *slash = strrchr(exe, '/');
    if (!slash)
        return -1;
    if (slash == exe)
        slash[1] = '\0';
    else
        *slash = '\0';

    char bin_dir[4096];
    snprintf(bin_dir, sizeof(bin_dir), "%s", exe);

    if (has_layout(exe)) {
        snprintf(out, out_size, "%s", exe);
        return 0;
    }

    char *parent = strrchr(exe, '/');
    if (parent) {
        if (parent == exe)
            parent[1] = '\0';
        else
            *parent = '\0';

        if (has_layout(exe)) {
            snprintf(out, out_size, "%s", exe);
            return 0;
        }
    }

    snprintf(out, out_size, "%s", bin_dir);
    return 0;
}
