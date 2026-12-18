/*
 * board.c —— 棋盘状态：初始化、交换、下落补石
 *
 * 实现 board.h 声明的接口。本文件只负责"棋盘长什么样"，
 * 不判断三连、不算分——那些属于 match.c，调用顺序由控制器决定。
 */
#include <stdlib.h>
#include "board.h"

/* 随机填满整个棋盘。
 * 开局可能出现三连，按头文件约定由调用方检查后重来：
 *     do { board_init(&b); } while (match_exists(&b));
 * 注意：本函数不调用 srand，随机种子由 main（或控制器）统一设置，
 * 避免这里重置 srand 打乱其它模块的随机序列。 */
void board_init(Board *b)
{
    if (b == NULL) return;

    for (int r = 0; r < ROWS; r++)
        for (int c = 0; c < COLS; c++)
            b->cell[r][c] = rand() % GEMS;
}

/* 坐标是否落在棋盘内：边界只在这里定义一次，别处都复用它 */
int board_in_range(int r, int c)
{
    return r >= 0 && r < ROWS && c >= 0 && c < COLS;
}

/* 是否上下左右相邻：用"行差 + 列差 == 1"判断，
 * 自动排除斜向（差 2）和同一格（差 0）。先挡越界，
 * 否则 (-1,0) 和 (0,0) 会被算成相邻。 */
int board_is_adjacent(Pos p, Pos q)
{
    if (!board_in_range(p.r, p.c) || !board_in_range(q.r, q.c)) return 0;

    int dr = p.r - q.r;
    int dc = p.c - q.c;
    if (dr < 0) dr = -dr;
    if (dc < 0) dc = -dc;

    return (dr + dc) == 1;
}

/* 交换两格内容。
 * 头文件约定调用前坐标已合法，这里仍留一次越界检查：
 * 坐标来自鼠标点击，多一层防御成本极低，出错时静默不动即可。
 * 交换两次等于没换，这正是"无效交换回滚"能成立的原因。 */
void board_swap(Board *b, Pos p, Pos q)
{
    if (b == NULL) return;
    if (!board_in_range(p.r, p.c) || !board_in_range(q.r, q.c)) return;

    int tmp = b->cell[p.r][p.c];
    b->cell[p.r][p.c] = b->cell[q.r][q.c];
    b->cell[q.r][q.c] = tmp;
}

/* 逐列下落 + 顶部补新宝石（合并在一次遍历里完成）。
 *
 * 双指针原地压缩：
 *   write —— 下一个非空宝石要落到的位置，从最底行开始往上退；
 *   r     —— 正在读的原始位置，从最底行往上扫。
 * 摸到非空宝石就搬到 write 处，再把老家清成 EMPTY；摸到空就跳过。
 * 扫完后 write 以上的位置正好是空出来的顶部，直接填随机新宝石。
 *
 * 关键点：每轮 write 都 >= r，写入位置要么已处理过、要么就是当前行，
 * 所以不会覆盖还没读到的数据，可以原地完成，O(ROWS*COLS)。
 * if (write != r) 不能省：宝石本来就在正确位置时去清"老家"，
 * 会把刚放好的宝石又擦掉，表现为"底部莫名少宝石"。 */
void board_collapse(Board *b)
{
    if (b == NULL) return;

    for (int c = 0; c < COLS; c++) {
        int write = ROWS - 1;

        for (int r = ROWS - 1; r >= 0; r--) {
            if (b->cell[r][c] != EMPTY) {
                b->cell[write][c] = b->cell[r][c];
                if (write != r) b->cell[r][c] = EMPTY;
                write--;
            }
        }

        /* 顶部腾出的空格补入随机新宝石，可能立刻形成新的三连（级联来源） */
        while (write >= 0) {
            b->cell[write][c] = rand() % GEMS;
            write--;
        }
    }
}

/* 读单格：越界返回 EMPTY 而不是 0，
 * 否则越界会读出一颗"红色宝石"，把调用方的 bug 藏起来 */
int board_get(const Board *b, int r, int c)
{
    if (b == NULL || !board_in_range(r, c)) return EMPTY;
    return b->cell[r][c];
}

/* 写单格：越界直接忽略；不校验 v 的范围，
 * 因为测试用例需要手工摆出任意盘面 */
void board_set(Board *b, int r, int c, int v)
{
    if (b == NULL || !board_in_range(r, c)) return;
    b->cell[r][c] = v;
}
