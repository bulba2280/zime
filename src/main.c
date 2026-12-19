#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "flib.h"
#include "ast.h"
#include "parser.h"
#include "codegen.h"
#include "build_cfg.h"

static void print_usage(const char *prog) {
    fprintf(stderr,
        "Usage:\n"
        "  %s build [file.zime]   (default: build.zime)\n"
        "  %s run   [file.zime]   (default: build.zime)\n"
        "  %s check [file.zime]   (parse only; '-' reads stdin)\n",
        prog, prog, prog
    );
}

static char *read_stdin(void) {
    size_t cap = 4096;
    size_t len = 0;
    char *buf = malloc(cap);
    if (!buf)
        return NULL;

    for (;;) {
        if (len + 2 > cap) {
            char *next = realloc(buf, cap * 2);
            if (!next) {
                free(buf);
                return NULL;
            }
            buf = next;
            cap *= 2;
        }

        size_t n = fread(buf + len, 1, cap - len - 1, stdin);
        len += n;
        if (n == 0)
            break;
    }

    buf[len] = '\0';
    return buf;
}

static int check_source(const char *src, const char *filename) {
    Arena arena;
    arena_init(&arena);

    Program *program = parse_program(src, filename, &arena);
    arena_free(&arena);
    return program ? 0 : 1;
}

static int check_file(const char *path) {
    if (!file_Exists(path)) {
        fprintf(stderr, "File not found: %s\n", path);
        return 1;
    }

    char *src = read_File(path);
    if (!src) {
        fprintf(stderr, "flib error: %s\n", flib_LastError());
        return 1;
    }

    int result = check_source(src, path);
    free(src);
    return result;
}

static int build_project(const BuildConfig *cfg) {
    if (!file_Exists(cfg->entry)) {
        fprintf(stderr, "File not found: %s\n", cfg->entry);
        return 1;
    }

    make_Dir("build");

    char *src = read_File(cfg->entry);
    if (!src) {
        fprintf(stderr, "flib error: %s\n", flib_LastError());
        return 1;
    }

    const char *gen_c = "build/out.c";
    FILE *out = fopen(gen_c, "w");
    if (!out) {
        perror("fopen build/out.c");
        free(src);
        return 1;
    }

    int result = transpile(src, cfg->entry, out);
    fclose(out);
    free(src);

    if (result != 0) {
        remove(gen_c);
        return 1;
    }

    char cmd[2048];
    build_cfg_make_cmd(cfg, gen_c, cmd, sizeof(cmd));
    printf("[build] %s\n", cmd);

    if (system(cmd) != 0) {
        fprintf(stderr, "Build failed\n");
        return 1;
    }
    return 0;
}

int main(int argc, char **argv) {
    if (argc < 2) {
        print_usage(argv[0]);
        return 1;
    }

    const char *cmd = argv[1];
    if (strcmp(cmd, "build") != 0 && strcmp(cmd, "run") != 0 &&
        strcmp(cmd, "check") != 0) {
        fprintf(stderr, "Unknown command: %s\n", cmd);
        print_usage(argv[0]);
        return 1;
    }

    if (strcmp(cmd, "check") == 0) {
        if (argc >= 3) {
            if (strcmp(argv[2], "-") == 0) {
                char *src = read_stdin();
                if (!src) {
                    fprintf(stderr, "Failed to read stdin\n");
                    return 1;
                }
                int result = check_source(src, "stdin.zime");
                free(src);
                return result;
            }
            return check_file(argv[2]);
        }

        BuildConfig check_cfg;
        build_cfg_init(&check_cfg);
        if (build_cfg_load("build.zime", &check_cfg) != 0) {
            fprintf(stderr, "No file specified and build.zime not found\n");
            return 1;
        }
        return check_file(check_cfg.entry);
    }

    BuildConfig cfg;
    build_cfg_init(&cfg);

    if (argc >= 3) {
        // Прямой запуск конкретного файла: ./zime run test.zime
        snprintf(cfg.entry, sizeof(cfg.entry), "%s", argv[2]);
    } else if (build_cfg_load("build.zime", &cfg) != 0) {
        fprintf(stderr, "No file specified and build.zime not found\n");
        return 1;
    }

    // Значения по умолчанию для прямого запуска без build.zime.
    if (cfg.include_count == 0)
        snprintf(cfg.includes[cfg.include_count++],
                 sizeof(cfg.includes[0]), "include");
    if (cfg.lib_count == 0)
        snprintf(cfg.libs[cfg.lib_count++],
                 sizeof(cfg.libs[0]), "lib/libflib.a");

    if (build_project(&cfg) != 0) return 1;

    if (strcmp(cmd, "build") == 0) {
        printf("Built: %s\n", cfg.out_bin);
        return 0;
    }

    char run_cmd[512];
    snprintf(run_cmd, sizeof(run_cmd), "./%s", cfg.out_bin);
    return system(run_cmd);
}
