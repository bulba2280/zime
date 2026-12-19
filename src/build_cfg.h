#pragma once

#define MAX_BUILD_ITEMS 32

typedef struct {
    char entry[256];
    char out_bin[256];
    char includes[MAX_BUILD_ITEMS][256];
    int  include_count;
    char c_sources[MAX_BUILD_ITEMS][256];
    int  c_source_count;
    char libs[MAX_BUILD_ITEMS][256];
    int  lib_count;
    char flags[MAX_BUILD_ITEMS][256];
    int  flag_count;
} BuildConfig;

// Заполняет конфиг значениями по умолчанию
void build_cfg_init(BuildConfig *cfg);

// Читает build.zime через Flib и заполняет cfg */
int build_cfg_load(const char *path, BuildConfig *cfg);

// Собирает итоговую команду gcc -std=c23 ... в out_cmd */
void build_cfg_make_cmd(const BuildConfig *cfg, const char *gen_c,
                        char *out_cmd, unsigned long out_size);
