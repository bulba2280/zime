#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

typedef int32_t i32;
typedef uint8_t u8;
typedef float f32;
typedef double f64;
typedef const char* str;

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <flib.h>
void print_os(void) {
    if (file_Exists("/etc/os-release")) {
        str data = read_File("/etc/os-release");
        if (data != nullptr) {
            str p = strstr(data, "PRETTY_NAME=");
            if (p != nullptr) {
                str start = p + 12;
                str endp = strchr(start, '\n');
                printf("OS     : ");
                if (endp != nullptr) {
                    printf("%.*s\n", (int)(endp - start), start);
                } else {
                    printf("%s\n", start);
                }
            } else {
                printf("OS     : Linux\n");
            }
            free((void*)data);
        }
    } else {
        printf("OS     : Unknown\n");
    }
}

void print_uptime(void) {
    if (file_Exists("/proc/uptime")) {
        str data = read_File("/proc/uptime");
        if (data != nullptr) {
            i32 secs = atoi(data);
            i32 hours = secs / 3600;
            i32 mins = (secs - hours * 3600) / 60;
            printf("Uptime : %dh %dm\n", hours, mins);
            free((void*)data);
        }
    }
}

i32 main(void) {
    str user = getenv("USER");
    str shell = getenv("SHELL");
    str term = getenv("TERM");
    printf("\n");
    printf("   ______     ");
    if (user != nullptr) {
        printf("%s\n", user);
    } else {
        printf("user\n");
    }
    printf("  |___  /     -----------\n");
    printf("     / /      ");
    print_os();
    printf("    / /__     ");
    print_uptime();
    printf("   /_____|    ");
    if (shell != nullptr) {
        printf("Shell  : %s\n", shell);
    } else {
        printf("Shell  : unknown\n");
    }
    printf("              ");
    if (term != nullptr) {
        printf("Term   : %s\n", term);
    } else {
        printf("Term   : unknown\n");
    }
    printf("\n");
    return 0;
}

