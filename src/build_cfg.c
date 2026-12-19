#include "build_cfg.h"
#include "flib.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

void build_cfg_init(BuildConfig *cfg) {
    memset(cfg, 0, sizeof(*cfg));
    snprintf(cfg->entry, sizeof(cfg->entry), "main.zime");
    snprintf(cfg->out_bin, sizeof(cfg->out_bin), "build/zime_out");
}

static int extract_quoted(const char *line, char *dst, size_t dst_size) {
    const char *start = strchr(line, '"');
    if (!start) return -1;
    start++;
    const char *end = strchr(start, '"');
    if (!end) return -1;

    size_t len = (size_t)(end - start);
    if (len >= dst_size) len = dst_size - 1;
    memcpy(dst, start, len);
    dst[len] = '\0';
    return 0;
}

static const char *skip_ws(const char *s) {
    while (*s == ' ' || *s == '\t' || *s == '\r') s++;
    return s;
}

int build_cfg_load(const char *path, BuildConfig *cfg) {
    if (!file_Exists(path)) return -1;

    char *text = read_File(path);
    if (!text) {
        fprintf(stderr, "flib error: %s\n", flib_LastError());
        return -1;
    }

    char *line = text;
    while (*line != '\0') {
        char *next = strchr(line, '\n');
        if (next) *next = '\0';

        const char *p = skip_ws(line);
        // Пропускаем пустые строки и комментарии --
        if (*p != '\0' && !(p[0] == '-' && p[1] == '-')) {
            char val[256];
            if (extract_quoted(p, val, sizeof(val)) == 0) {
                if (strncmp(p, "entry", 5) == 0 && isspace((unsigned char)p[5])) {
                    snprintf(cfg->entry, sizeof(cfg->entry), "%s", val);
                } else if (strncmp(p, "out", 3) == 0 && isspace((unsigned char)p[3])) {
                    snprintf(cfg->out_bin, sizeof(cfg->out_bin), "%s", val);
                } else if (strncmp(p, "include", 7) == 0 && isspace((unsigned char)p[7])) {
                    if (cfg->include_count < MAX_BUILD_ITEMS)
                        snprintf(cfg->includes[cfg->include_count++],
                                 sizeof(cfg->includes[0]), "%s", val);
                } else if (strncmp(p, "csrc", 4) == 0 && isspace((unsigned char)p[4])) {
                    if (cfg->c_source_count < MAX_BUILD_ITEMS)
                        snprintf(cfg->c_sources[cfg->c_source_count++],
                                 sizeof(cfg->c_sources[0]), "%s", val);
                } else if (strncmp(p, "lib", 3) == 0 && isspace((unsigned char)p[3])) {
                    if (cfg->lib_count < MAX_BUILD_ITEMS)
                        snprintf(cfg->libs[cfg->lib_count++],
                                 sizeof(cfg->libs[0]), "%s", val);
                } else if (strncmp(p, "flag", 4) == 0 && isspace((unsigned char)p[4])) {
                    if (cfg->flag_count < MAX_BUILD_ITEMS)
                        snprintf(cfg->flags[cfg->flag_count++],
                                 sizeof(cfg->flags[0]), "%s", val);
                }
            }
        }

        if (!next) break;
        line = next + 1;
    }

    free(text);
    return 0;
}

void build_cfg_make_cmd(const BuildConfig *cfg, const char *gen_c,
                        char *out_cmd, unsigned long out_size) {
    size_t pos = 0;
    pos += (size_t)snprintf(out_cmd + pos, out_size - pos,
                            "gcc -std=c23 %s", gen_c);

    for (int i = 0; i < cfg->c_source_count; i++)
        pos += (size_t)snprintf(out_cmd + pos, out_size - pos, " %s", cfg->c_sources[i]);

    for (int i = 0; i < cfg->include_count; i++)
        pos += (size_t)snprintf(out_cmd + pos, out_size - pos, " -I%s", cfg->includes[i]);

    for (int i = 0; i < cfg->flag_count; i++)
        pos += (size_t)snprintf(out_cmd + pos, out_size - pos, " %s", cfg->flags[i]);

    for (int i = 0; i < cfg->lib_count; i++)
        pos += (size_t)snprintf(out_cmd + pos, out_size - pos, " %s", cfg->libs[i]);

    snprintf(out_cmd + pos, out_size - pos, " -o %s", cfg->out_bin);
}
