#include "demo_buf.h"
#include <stdio.h>
#include <stdlib.h>

struct DemoBuf {
    int a;
    int b;
};

DemoBuf *demo_buf_new(int a, int b) {
    DemoBuf *buf = calloc(1, sizeof(DemoBuf));
    if (buf == NULL) {
        return NULL;
    }
    buf->a = a;
    buf->b = b;
    printf("[lib] demo_buf_new(%d, %d)\n", a, b);
    return buf;
}

void demo_buf_free(DemoBuf *buf) {
    if (buf == NULL) {
        return;
    }
    printf("[lib] demo_buf_free(a=%d, b=%d)\n", buf->a, buf->b);
    free(buf);
}

int demo_buf_sum(const DemoBuf *buf) {
    if (buf == NULL) {
        return 0;
    }
    return buf->a + buf->b;
}
