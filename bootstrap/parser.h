#pragma once

#include "ast.h"
Program *parse_program(const char *src, const char *filename, Arena *arena);
