#include "ast.h"

#include <stddef.h>
#include <stdlib.h>
#include <string.h>

struct ArenaChunk {
    ArenaChunk *next;
    size_t used;
    size_t cap;
    max_align_t align;
    unsigned char data[];
};

#define ARENA_MIN_CHUNK 4096

void arena_init(Arena *a) {
    a->head = NULL;
}

void arena_free(Arena *a) {
    ArenaChunk *chunk = a->head;
    while (chunk) {
        ArenaChunk *next = chunk->next;
        free(chunk);
        chunk = next;
    }
    a->head = NULL;
}

static size_t align_up(size_t value, size_t alignment) {
    return (value + alignment - 1) / alignment * alignment;
}

void *arena_alloc(Arena *a, size_t size) {
    const size_t alignment = _Alignof(max_align_t);
    size = align_up(size == 0 ? 1 : size, alignment);

    ArenaChunk *chunk = a->head;
    if (!chunk || chunk->cap - chunk->used < size) {
        size_t cap = size > ARENA_MIN_CHUNK ? size : ARENA_MIN_CHUNK;
        chunk = malloc(sizeof(ArenaChunk) + cap);
        if (!chunk)
            abort();
        chunk->next = a->head;
        chunk->used = 0;
        chunk->cap = cap;
        a->head = chunk;
    }

    void *ptr = chunk->data + chunk->used;
    chunk->used += size;
    memset(ptr, 0, size);
    return ptr;
}

void *arena_realloc(Arena *a, void *old, size_t old_size, size_t new_size) {
    void *ptr = arena_alloc(a, new_size);
    if (old) {
        size_t copy = old_size < new_size ? old_size : new_size;
        memcpy(ptr, old, copy);
    }
    return ptr;
}

char *arena_strndup(Arena *a, const char *s, size_t n) {
    char *copy = arena_alloc(a, n + 1);
    memcpy(copy, s, n);
    copy[n] = '\0';
    return copy;
}

char *arena_strdup(Arena *a, const char *s) {
    return arena_strndup(a, s, strlen(s));
}
