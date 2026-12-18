/*
 * match.c —— 匹配判定、扫描入队、级联消除
 *
 * 四个函数的分工：
 *   match_has_at() —— 单格判断：这一格是否处在长度 >= 3 的横排或竖排里
 *   match_exists() —— 全盘判断：还有没有匹配（开局重来、死局判断用）
 *   match_collect()—— 扫描全盘，把匹配格去重后压进队列
 *   match_resolve()—— 完整级联：扫描-入队-消除-下落，循环到无匹配
 *
 * 棋盘怎么变由 board.c 负责（board_collapse 一次完成下落+补石），
 * 这个文件只负责"谁该消、消完再扫"。
 */
#include <stddef.h>   /* NULL */
#include "match.h"

#define SCORE_PER_GEM 10   /* 每消除一格的基础分 */
#define MAX_ROUNDS    500  /* 级联轮数兜底，防极端随机情况死循环 */

/* ---------- 单格判断 ---------- */

/* 从 (r,c) 出发向左右、上下各数一遍同类宝石，
 * 任一方向连成 3 个及以上，就说明这一格属于匹配。
 * 交换合法性验证只需要对换过去的两个格子各调一次这个函数，
 * 比整盘扫一遍快，而且结论一样：交换只可能影响这两格所在的横竖两条线。 */
int match_has_at(const Board *b, int r, int c)
{
    if (b == NULL || !board_in_range(r, c)) return 0;

    int v = b->cell[r][c];
    if (v == EMPTY) return 0;      /* 空格不算匹配 */

    /* 横向：往左数 + 往右数 + 自己 */
    int cnt = 1;
    for (int k = c - 1; k >= 0 && b->cell[r][k] == v; k--) cnt++;
    for (int k = c + 1; k < COLS && b->cell[r][k] == v; k++) cnt++;
    if (cnt >= 3) return 1;

    /* 纵向：往上数 + 往下数 + 自己 */
    cnt = 1;
    for (int k = r - 1; k >= 0 && b->cell[k][c] == v; k--) cnt++;
    for (int k = r + 1; k < ROWS && b->cell[k][c] == v; k++) cnt++;
    if (cnt >= 3) return 1;

    return 0;
}

/* ---------- 全盘判断 ---------- */

/* 横、纵各扫一遍三连，找到就返回 1。
 * 只读，不分配队列，不改棋盘——开局重试、判死局都靠它。 */
int match_exists(const Board *b)
{
    if (b == NULL) return 0;

    for (int r = 0; r < ROWS; r++) {
        for (int c = 0; c + 2 < COLS; c++) {
            int v = b->cell[r][c];
            if (v != EMPTY && v == b->cell[r][c + 1] && v == b->cell[r][c + 2])
                return 1;
        }
    }

    for (int c = 0; c < COLS; c++) {
        for (int r = 0; r + 2 < ROWS; r++) {
            int v = b->cell[r][c];
            if (v != EMPTY && v == b->cell[r + 1][c] && v == b->cell[r + 2][c])
                return 1;
        }
    }

    return 0;
}

/* ---------- 扫描入队 ---------- */

/* 用"游程"扫描：指针 c 停在某段起点，end 一路推到这段末尾，
 * 段长 >= 3 就把整段每一格压入队列；否则整段跳过。
 * 每个格子只被访问一次，横纵各一遍，O(ROWS*COLS)。
 * 交叉格（横竖都属于匹配）靠 q_contains 去重，保证只入队一次，
 * 后续消除和计分也就只算一次。 */
int match_collect(const Board *b, PosQueue *q)
{
    if (b == NULL || q == NULL) return 0;

    /* 横向 */
    for (int r = 0; r < ROWS; r++) {
        int c = 0;
        while (c < COLS) {
            int v = b->cell[r][c];
            int end = c;
            if (v != EMPTY) {
                while (end + 1 < COLS && b->cell[r][end + 1] == v) end++;
            }
            if (v != EMPTY && end - c + 1 >= 3) {
                for (int k = c; k <= end; k++) {
                    Pos p = {r, k};
                    if (!q_contains(q, p)) q_push(q, p);
                }
            }
            c = end + 1;
        }
    }

    /* 纵向 */
    for (int c = 0; c < COLS; c++) {
        int r = 0;
        while (r < ROWS) {
            int v = b->cell[r][c];
            int end = r;
            if (v != EMPTY) {
                while (end + 1 < ROWS && b->cell[end + 1][c] == v) end++;
            }
            if (v != EMPTY && end - r + 1 >= 3) {
                for (int k = r; k <= end; k++) {
                    Pos p = {k, c};
                    if (!q_contains(q, p)) q_push(q, p);
                }
            }
            r = end + 1;
        }
    }

    return q->count;
}

/* ---------- 级联消除 ---------- */

/* 一轮 = 扫描 -> 入队 -> 消除 -> 下落补石；只要补石后又有匹配就再来一轮。
 * 返回累计消除的格子数，score 内部累加（每格 10 分，第 n 轮乘 n）。
 *
 * 调用方传入的 q 会被当作工作队列反复使用，函数返回时它是空的。
 * 循环退出条件只有两个：扫描不到匹配，或轮数超过兜底上限。 */
int match_resolve(Board *b, PosQueue *q, int *score)
{
    if (b == NULL || q == NULL) return 0;

    int total = 0;
    int round = 0;

    for (;;) {
        if (round >= MAX_ROUNDS) break;      /* 兜底：正常盘面远到不了这里 */

        q_clear(q);
        if (match_collect(b, q) == 0) break; /* 没有匹配，级联结束 */

        round++;

        int cleared = 0;
        Pos p;
        while (q_pop(q, &p)) {               /* 出队一个消一个，顺序即消除顺序 */
            if (!board_in_range(p.r, p.c)) continue;
            if (b->cell[p.r][p.c] == EMPTY) continue;   /* 去重兜底，不重复计分 */
            board_set(b, p.r, p.c, EMPTY);
            cleared++;
        }

        total += cleared;
        if (score != NULL) *score += cleared * SCORE_PER_GEM * round;

        board_collapse(b);                   /* 下落 + 顶部补新宝石，可能带来新匹配 */
    }

    return total;
}
