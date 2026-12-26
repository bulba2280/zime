#ifndef DEMO_BUF_H
#define DEMO_BUF_H

typedef struct DemoBuf DemoBuf;

DemoBuf *demo_buf_new(int a, int b);
void demo_buf_free(DemoBuf *buf);
int demo_buf_sum(const DemoBuf *buf);

#endif
