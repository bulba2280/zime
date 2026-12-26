#define _POSIX_C_SOURCE 200809L

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>
#include "flib.h"
#include "ast.h"
#include "parser.h"
#include "codegen.h"
#include "ng_ast_bridge.h"
#include "paths.h"

static int find_zime_ng(char *out, size_t out_size) {
    char home[2048];
    if (zime_home(home, sizeof(home)) == 0 &&
        strlen(home) + sizeof("/bin/zime-ng") <= out_size) {
        snprintf(out, out_size, "%s/bin/zime-ng", home);
        if (file_Exists(out))
            return 0;
    }
    const char *fallback = "./bin/zime-ng";
    if (file_Exists(fallback)) {
        snprintf(out, out_size, "%s", fallback);
        return 0;
    }
    snprintf(out, out_size, "%s", "bin/zime-ng");
    return 0;
}

static int run_tool(const char *path, char *const argv[]) {
    pid_t pid = fork();
    if (pid < 0) {
        perror("fork");
        return 1;
    }
    if (pid == 0) {
        execv(path, argv);
        perror(path);
        _exit(127);
    }
    int status = 0;
    if (waitpid(pid, &status, 0) < 0) {
        perror("waitpid");
        return 1;
    }
    if (WIFEXITED(status))
        return WEXITSTATUS(status);
    if (WIFSIGNALED(status))
        return 128 + WTERMSIG(status);
    return 1;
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

static int internal_check(int argc, char **argv) {
    if (argc != 3) {
        fprintf(stderr, "zime: __check <file|->\n");
        return 1;
    }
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

static int internal_ast(int argc, char **argv) {
    if (argc != 4) {
        fprintf(stderr, "zime: __ast <source> <out>\n");
        return 1;
    }
    char *src = read_File(argv[2]);
    if (!src) {
        fprintf(stderr, "flib error: %s\n", flib_LastError());
        return 1;
    }
    int rc = ng_write_ast_file(src, argv[2], argv[3]);
    free(src);
    return rc == 0 ? 0 : 1;
}

static int internal_transpile(int argc, char **argv) {
    if (argc < 4) {
        fprintf(stderr, "zime: __transpile <source> <out.c> [--plan file] [--strict]\n");
        return 1;
    }
    const char *source = argv[2];
    const char *out_path = argv[3];
    const char *plan_path = NULL;
    bool strict = false;

    for (int i = 4; i < argc; i++) {
        if (strcmp(argv[i], "--plan") == 0 && i + 1 < argc) {
            plan_path = argv[++i];
        } else if (strcmp(argv[i], "--strict") == 0) {
            strict = true;
        } else {
            fprintf(stderr, "zime: unknown transpile option: %s\n", argv[i]);
            return 1;
        }
    }

    char *src = read_File(source);
    if (!src) {
        fprintf(stderr, "flib error: %s\n", flib_LastError());
        return 1;
    }
    FILE *out = fopen(out_path, "w");
    if (!out) {
        perror(out_path);
        free(src);
        return 1;
    }

    int result = transpile_with_ng_plan(src, source, out, plan_path != NULL,
                                        strict, plan_path);
    fclose(out);
    free(src);

    if (result != 0) {
        remove(out_path);
        return 1;
    }
    return 0;
}

int main(int argc, char **argv) {
    if (argc >= 2) {
        if (strcmp(argv[1], "__check") == 0)
            return internal_check(argc, argv);
        if (strcmp(argv[1], "__ast") == 0)
            return internal_ast(argc, argv);
        if (strcmp(argv[1], "__transpile") == 0)
            return internal_transpile(argc, argv);
    }

    char path[4096];
    find_zime_ng(path, sizeof(path));
    if (argc >= 2 && strcmp(argv[1], "ng") == 0)
        return run_tool(path, argv + 1);
    return run_tool(path, argv);
}
