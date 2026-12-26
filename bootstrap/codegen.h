#pragma once

#include <stdbool.h>
#include <stdio.h>

int transpile(const char *src, const char *filename, FILE *out);
int transpile_with_ng_plan(const char *src, const char *filename, FILE *out,
                           bool ng_enabled, bool ng_strict,
                           const char *plan_path);
