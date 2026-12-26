#pragma once

#include <stdbool.h>
#include <stddef.h>

typedef struct {
    char *name;
    char *free_fn;
    bool cleanup;
} NgOwnedLocal;

typedef struct {
    NgOwnedLocal *locals;
    size_t count;
    size_t cap;
    bool has_error;
    int error_line;
    int error_column;
    char error[512];
} NgFnPlan;

typedef struct NgPlanSet NgPlanSet;

NgPlanSet *ng_plan_set_load(const char *path);
void ng_plan_set_free(NgPlanSet *set);
NgFnPlan *ng_plan_set_find(NgPlanSet *set, const char *fn_name);

NgOwnedLocal *ng_fn_plan_find(NgFnPlan *plan, const char *name);
void ng_fn_plan_free(NgFnPlan *plan);
