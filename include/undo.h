#ifndef UNDO_H
#define UNDO_H
#include "board.h"

#define UNDO_DEPTH 20

typedef struct {
    int cell[ROWS][COLS];
    int score;
} Snapshot;

typedef struct {
    Snapshot data[UNDO_DEPTH];
    int top;
} UndoStack;

void us_init(UndoStack *s);
int  us_push(UndoStack *s, const Board *b, int score);
int  us_pop(UndoStack *s, Board *b, int *score);

#endif
