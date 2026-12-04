#ifndef VIEW_H
#define VIEW_H
#include "board.h"
#include "input.h"

/* 图形库选型（raylib 或 Win32 GDI）只在 view.c 里出现，
   其他文件不需要知道用了哪个库 */
int  view_init(void);
void view_close(void);

/* 画一帧：棋盘、分数、已选中格（has_first 为 0 时忽略 first） */
void view_draw(const Board *b, int score, Pos first, int has_first);

/* 取一次输入。返回 1 表示取到事件，0 表示暂时没有 */
int  view_poll(Input *in);

/* 节流，避免空转把 CPU 打满 */
void view_wait(int ms);

#endif
