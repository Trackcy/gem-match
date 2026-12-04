#ifndef UI_H
#define UI_H
#include "board.h"

void ui_draw(const Board *b, int score);

/* 读一次输入。返回 1 表示拿到两个坐标，2 表示撤销，0 表示退出 */
int ui_read(Pos *a, Pos *b);

#endif
