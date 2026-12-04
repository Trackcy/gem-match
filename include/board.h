#ifndef BOARD_H
#define BOARD_H

#define ROWS 8
#define COLS 8
#define GEMS 5

typedef struct {
    int cell[ROWS][COLS];
} Board;

typedef struct { int r, c; } Pos;

int  board_init(Board *b);
int  board_in_range(int r, int c);
int  board_swap(Board *b, Pos p, Pos q);
void board_collapse(Board *b);
int  board_get(const Board *b, int r, int c);
void board_set(Board *b, int r, int c, int v);

#endif
