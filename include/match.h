#ifndef MATCH_H
#define MATCH_H
#include "board.h"
#include "queue.h"

/* 该格是否落在长度 >= 3 的横排或竖排里 */
int match_has_at(const Board *b, int r, int c);

/* 棋盘上是否还存在任何匹配 */
int match_exists(const Board *b);

/* 扫描全盘，匹配格去重后压入 q，返回入队数量 */
int match_collect(const Board *b, PosQueue *q);

/* 一次完整级联：扫描-入队-消除-下落，循环到无匹配
   score 内部累加，返回本轮消除的格子总数 */
int match_resolve(Board *b, PosQueue *q, int *score);

#endif
