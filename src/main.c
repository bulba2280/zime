#define _POSIX_C_SOURCE 200809L

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>
#include "flib.h"
#include "ast.h"
#include "parser.h"
#include "codegen.h"
#include "build_cfg.h"
#include "paths.h"

static void print_usage(const char *prog) {
    fprintf(stderr,
        "Usage:\n"
        "  %s build [file.zime]   (default: build.zime)\n"
        "  %s run   [file.zime]   (default: build.zime)\n"
        "  %s check [file.zime]   (parse only; '-' reads stdin)\n",
        prog, prog, prog
    );
}

static int find_default_resource(const char *relative, char *out, size_t out_size) {
    char home[1024];
    if (zime_home(home, sizeof(home)) == 0) {
        size_t home_len = strlen(home);
        size_t rel_len = strlen(relative);
        if (home_len + rel_len + 2 <= out_size) {
            memcpy(out, home, home_len);
            out[home_len] = '/';
            memcpy(out + home_len + 1, relative, rel_len + 1);
            if (file_Exists(out))
                return 0;
        }
    }
    if (strlen(relative) < out_size) {
        strcpy(out, relative);
        return -1;
    }
    out[0] = '\0';
    return -1;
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

static int build_project(const BuildConfig *base) {
    if (!file_Exists(base->entry)) {
        fprintf(stderr, "File not found: %s\n", base->entry);
        return 1;
    }

    make_Dir("build");

    char *src = read_File(base->entry);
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

    int result = transpile(src, base->entry, out);
    fclose(out);
    free(src);

    if (result != 0) {
        remove(gen_c);
        return 1;
    }

    BuildConfig cfg = *base;
    char *generated = read_File(gen_c);
    if (generated && strstr(generated, "flib.h") != NULL) {
        if (cfg.include_count == 0) {
            char path[sizeof(cfg.includes[0])];
            find_default_resource("vendor/flib/include", path, sizeof(path));
            snprintf(cfg.includes[cfg.include_count++],
                     sizeof(cfg.includes[0]), "%s", path);
        }
        if (cfg.lib_count == 0) {
            char path[sizeof(cfg.libs[0])];
            find_default_resource("vendor/flib/lib/libflib.a", path, sizeof(path));
            snprintf(cfg.libs[cfg.lib_count++],
                     sizeof(cfg.libs[0]), "%s", path);
        }
    }
    if (generated && strstr(generated, "math.h") != NULL) {
        bool have_lm = false;
        for (int i = 0; i < cfg.flag_count; i++) {
            if (strcmp(cfg.flags[i], "-lm") == 0)
                have_lm = true;
        }
        if (!have_lm && cfg.flag_count < MAX_BUILD_ITEMS) {
            snprintf(cfg.flags[cfg.flag_count++],
                     sizeof(cfg.flags[0]), "-lm");
        }
    }
    free(generated);

    char cmd[4096];
    build_cfg_make_cmd(&cfg, gen_c, cmd, sizeof(cmd));
    printf("[build] %s\n", cmd);

    if (system(cmd) != 0) {
        fprintf(stderr, "Build failed\n");
        return 1;
    }
    return 0;
}

static int run_program(const char *binary, char **args, int arg_count) {
    char path[512];
    if (binary[0] == '/')
        snprintf(path, sizeof(path), "%s", binary);
    else
        snprintf(path, sizeof(path), "./%s", binary);

    char **child_argv = calloc((size_t)arg_count + 2, sizeof(char *));
    if (!child_argv) {
        perror("calloc");
        return 1;
    }
    child_argv[0] = path;
    for (int i = 0; i < arg_count; i++)
        child_argv[i + 1] = args[i];

    pid_t pid = fork();
    if (pid < 0) {
        perror("fork");
        free(child_argv);
        return 1;
    }
    if (pid == 0) {
        execv(path, child_argv);
        perror(path);
        _exit(127);
    }

    int status = 0;
    if (waitpid(pid, &status, 0) < 0) {
        perror("waitpid");
        free(child_argv);
        return 1;
    }
    free(child_argv);

    if (WIFEXITED(status))
        return WEXITSTATUS(status);
    if (WIFSIGNALED(status))
        return 128 + WTERMSIG(status);
    return 1;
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

    char **prog_args = NULL;
    int prog_argc = 0;
    if (strcmp(cmd, "run") == 0 && argc >= 3 && strcmp(argv[2], "--") == 0) {
        prog_args = argv + 3;
        prog_argc = argc - 3;
        if (build_cfg_load("build.zime", &cfg) != 0) {
            fprintf(stderr, "No file specified and build.zime not found\n");
            return 1;
        }
    } else if (argc >= 3) {
        snprintf(cfg.entry, sizeof(cfg.entry), "%s", argv[2]);
        if (strcmp(cmd, "run") == 0) {
            prog_args = argv + 3;
            prog_argc = argc - 3;
        }
    } else if (build_cfg_load("build.zime", &cfg) != 0) {
        fprintf(stderr, "No file specified and build.zime not found\n");
        return 1;
    }

    if (build_project(&cfg) != 0) return 1;

    if (strcmp(cmd, "build") == 0) {
        printf("Built: %s\n", cfg.out_bin);
        return 0;
    }

    return run_program(cfg.out_bin, prog_args, prog_argc);
}
