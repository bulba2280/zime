#include "ng_plan.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    char *fn_name;
    NgFnPlan plan;
} NgPlanEntry;

struct NgPlanSet {
    NgPlanEntry *items;
    size_t count;
    size_t cap;
};

static char *xstrdup(const char *s) {
    if (!s)
        return NULL;
    size_t n = strlen(s) + 1;
    char *copy = malloc(n);
    if (copy)
        memcpy(copy, s, n);
    return copy;
}

NgOwnedLocal *ng_fn_plan_find(NgFnPlan *plan, const char *name) {
    if (!plan || !name)
        return NULL;
    for (size_t i = 0; i < plan->count; i++) {
        if (plan->locals[i].name && strcmp(plan->locals[i].name, name) == 0)
            return &plan->locals[i];
    }
    return NULL;
}

void ng_fn_plan_free(NgFnPlan *plan) {
    if (!plan)
        return;
    for (size_t i = 0; i < plan->count; i++) {
        free(plan->locals[i].name);
        free(plan->locals[i].free_fn);
    }
    free(plan->locals);
    memset(plan, 0, sizeof(*plan));
}

static NgPlanEntry *plan_set_entry(NgPlanSet *set, const char *fn_name) {
    for (size_t i = 0; i < set->count; i++) {
        if (strcmp(set->items[i].fn_name, fn_name) == 0)
            return &set->items[i];
    }
    if (set->count == set->cap) {
        size_t cap = set->cap ? set->cap * 2 : 16;
        NgPlanEntry *items = realloc(set->items, cap * sizeof(*items));
        if (!items)
            return NULL;
        set->items = items;
        set->cap = cap;
    }
    NgPlanEntry *entry = &set->items[set->count++];
    memset(entry, 0, sizeof(*entry));
    entry->fn_name = xstrdup(fn_name);
    if (!entry->fn_name) {
        set->count--;
        return NULL;
    }
    return entry;
}

static bool plan_add_local(NgFnPlan *plan, const char *name,
                           const char *free_fn) {
    if (plan->count == plan->cap) {
        size_t cap = plan->cap ? plan->cap * 2 : 4;
        NgOwnedLocal *locals = realloc(plan->locals, cap * sizeof(*locals));
        if (!locals)
            return false;
        plan->locals = locals;
        plan->cap = cap;
    }
    NgOwnedLocal *local = &plan->locals[plan->count++];
    local->name = xstrdup(name);
    local->free_fn = xstrdup(free_fn);
    local->cleanup = true;
    if (!local->name || !local->free_fn) {
        free(local->name);
        free(local->free_fn);
        plan->count--;
        return false;
    }
    return true;
}

NgPlanSet *ng_plan_set_load(const char *path) {
    if (!path)
        return NULL;
    FILE *f = fopen(path, "r");
    if (!f)
        return NULL;
    NgPlanSet *set = calloc(1, sizeof(*set));
    if (!set) {
        fclose(f);
        return NULL;
    }
    char line[2048];
    while (fgets(line, sizeof(line), f)) {
        char cmd[32], fn[256], local[256], free_fn[256];
        if (sscanf(line, "%31s %255s %255s %255s",
                   cmd, fn, local, free_fn) != 4) {
            continue;
        }
        if (strcmp(cmd, "cleanup") != 0)
            continue;
        NgPlanEntry *entry = plan_set_entry(set, fn);
        if (!entry || !plan_add_local(&entry->plan, local, free_fn)) {
            fclose(f);
            ng_plan_set_free(set);
            return NULL;
        }
    }
    fclose(f);
    return set;
}

void ng_plan_set_free(NgPlanSet *set) {
    if (!set)
        return;
    for (size_t i = 0; i < set->count; i++) {
        free(set->items[i].fn_name);
        ng_fn_plan_free(&set->items[i].plan);
    }
    free(set->items);
    free(set);
}

NgFnPlan *ng_plan_set_find(NgPlanSet *set, const char *fn_name) {
    if (!set || !fn_name)
        return NULL;
    for (size_t i = 0; i < set->count; i++) {
        if (strcmp(set->items[i].fn_name, fn_name) == 0)
            return &set->items[i].plan;
    }
    return NULL;
}
