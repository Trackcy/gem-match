#ifndef UNDO_H
#define UNDO_H
#include "board.h"

#define UNDO_DEPTH 10

typedef struct {
    int cell[ROWS][COLS];
    int score;
} Snapshot;

typedef struct {
    Snapshot data[UNDO_DEPTH];
    int top;      /* 下一个可写位置，也等于当前栈内数量 */
} UndoStack;

void us_init(UndoStack *s);
int  us_push(UndoStack *s, const Board *b, int score);  /* 满时丢最旧，返回 1 */
int  us_pop(UndoStack *s, Board *b, int *score);        /* 空返回 0 */
int  us_empty(const UndoStack *s);

#endif
