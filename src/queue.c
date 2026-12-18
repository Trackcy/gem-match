/*
 * queue.c —— 循环队列：保存"本轮待消除的格子"
 *
 * 为什么用队列而不是普通数组：
 *   1) 先扫到的匹配先被消除，顺序和回合推进一致；
 *   2) 一轮消完再开下一轮，天然对应级联的节奏；
 *   3) 循环队列在定长数组上复用空间，入队/出队都是 O(1)，不 malloc。
 */
#include <stddef.h>   /* NULL */
#include "queue.h"

/* 置空队列。三个字段一起清，避免残留下标让 q_empty 判断错 */
void q_init(PosQueue *q)
{
    if (q == NULL) return;
    q->head = 0;
    q->tail = 0;
    q->count = 0;
}

/* 入队：满了返回 0。tail 到尾后取模绕回开头，这就是"循环" */
int q_push(PosQueue *q, Pos p)
{
    if (q == NULL || q->count >= QCAP) return 0;

    q->data[q->tail] = p;
    q->tail = (q->tail + 1) % QCAP;
    q->count++;
    return 1;
}

/* 出队：空了返回 0，元素经由 out 带回 */
int q_pop(PosQueue *q, Pos *out)
{
    if (q == NULL || q->count == 0) return 0;

    if (out != NULL) *out = q->data[q->head];
    q->head = (q->head + 1) % QCAP;
    q->count--;
    return 1;
}

/* 判空 */
int q_empty(const PosQueue *q)
{
    return (q == NULL) || (q->count == 0);
}

/* 去重查询：队列里已有这个坐标就返回 1。
 * 元素最多 64 个，线性扫描足够；用哈希表反而是过度设计。 */
int q_contains(const PosQueue *q, Pos p)
{
    if (q == NULL) return 0;

    for (int i = 0; i < q->count; i++) {
        int idx = (q->head + i) % QCAP;
        if (q->data[idx].r == p.r && q->data[idx].c == p.c) return 1;
    }
    return 0;
}

/* 清空：只重置下标和计数，不擦数据，O(1) */
void q_clear(PosQueue *q)
{
    if (q == NULL) return;
    q->head = 0;
    q->tail = 0;
    q->count = 0;
}
