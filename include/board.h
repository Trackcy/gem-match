#ifndef BOARD_H
#define BOARD_H

/* 棋盘尺寸与宝石种类：0..GEMS-1 表示宝石，EMPTY 表示空格 */
#define ROWS 8
#define COLS 8
#define GEMS 5
#define EMPTY (-1)

typedef struct {
    int cell[ROWS][COLS];
} Board;

typedef struct {
    int r, c;
} Pos;

/* 随机填满整个棋盘。可能生成开局三连，调用方需用 match_exists 检查后重来 */
void board_init(Board *b);

/* 坐标是否落在棋盘内 */
int board_in_range(int r, int c);

/* 两个格子是否上下左右相邻 */
int board_is_adjacent(Pos p, Pos q);

/* 交换两格内容，调用前保证 p、q 都合法 */
void board_swap(Board *b, Pos p, Pos q);

/* 逐列下落：非空格压到底部，顶部补入随机新宝石 */
void board_collapse(Board *b);

/* 读写单格。越界时 get 返回 EMPTY，set 直接忽略 */
int  board_get(const Board *b, int r, int c);
void board_set(Board *b, int r, int c, int v);

#endif
