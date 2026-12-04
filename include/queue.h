#ifndef QUEUE_H
#define QUEUE_H
#include "board.h"

#define QCAP 64

typedef struct {
    Pos data[QCAP];
    int head, tail, count;
} PosQueue;

void q_init(PosQueue *q);
int  q_push(PosQueue *q, Pos p);      /* 满了返回 0 */
int  q_pop(PosQueue *q, Pos *out);    /* 空了返回 0 */
int  q_empty(const PosQueue *q);
void q_clear(PosQueue *q);

#endif
