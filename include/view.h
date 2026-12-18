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

/* 画带关卡信息的一帧：level 从 0 开始；state 对应 game.h 的 LevelState：
   0 = 进行中，1 = 过关，2 = 失败。main.c 通过本函数显示 HUD 与结算面板。 */
void view_draw_level(const Board *b, int score, Pos first, int has_first,
                     int level, int level_count, int target,
                     int moves_left, int state);

/* 在 b 尚未交换时播放 p、q 两格的交换滑行动画，持续 ms 毫秒。
   动画期间视图自己按约 16ms 一帧刷新；返回后仍由调用者执行真正的交换并 view_draw。 */
void view_animate_swap(const Board *b, int score, Pos first, int has_first,
                       Pos p, Pos q, int ms);

/* 取一次输入。返回 1 表示取到事件，0 表示暂时没有 */
int  view_poll(Input *in);

/* 节流，避免空转把 CPU 打满 */
void view_wait(int ms);

#endif
