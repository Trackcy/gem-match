#include <stdio.h>
#include "game.h"
#include "match.h"
#include "view.h"

/* 各关目标分与步数 */
const int LEVEL_TARGET[LEVEL_COUNT] = { 800, 1500, 2400 };
const int LEVEL_MOVES[LEVEL_COUNT]  = { 20, 22, 25 };

/* ------------------------------------------------------------------
 * 当前回合待处理的交换坐标。
 * Game 结构体里只有一个 Pos first，放不下"两个坐标"，
 * 所以用文件级静态变量保存，main 里只有一个 Game 实例，安全。
 * ------------------------------------------------------------------ */
static Pos pending_a, pending_b;

/* ------------------------------------------------------------------
 * 用随机棋盘初始化，反复重来直到开局没有现成三连。
 * board_init 可能生成三连（board.h 注释说明调用方需用 match_exists 检查后重来），
 * 设上限防止极端情况下死循环。
 * ------------------------------------------------------------------ */
static void init_board_no_match(Board *b)
{
    int tries = 0;
    do {
        board_init(b);
        tries++;
    } while (match_exists(b) && tries < 100);
}

/* 开始某一关：棋盘、队列、撤销栈、日志、分数、回合、状态全部复位 */
static void start_level(Game *g, int level)
{
    init_board_no_match(&g->board);
    q_init(&g->q);
    us_init(&g->undo);
    log_init(&g->log);
    g->score = 0;
    g->turn = 1;
    g->first.r = 0;
    g->first.c = 0;
    g->has_first = 0;
    g->level = level;
    g->target = LEVEL_TARGET[level];
    g->moves_left = LEVEL_MOVES[level];
    g->moves_max = LEVEL_MOVES[level];
    g->state = ST_PLAYING;
    g->phase = PH_INPUT;
}

/* 重新开始整局：从第 1 关开始 */
static void new_game(Game *g)
{
    start_level(g, 0);
}

void game_init(Game *g)
{
    new_game(g);
}

int game_running(const Game *g)
{
    return g->phase != PH_OVER;
}

/* ------------------------------------------------------------------
 * 处理"点击了一个格子"：
 *  - 没有已选中的格子：记为第一格
 *  - 已有第一格且新格子与它相邻：记录两个坐标，进入交换验证
 *  - 已有第一格但不相邻：把新格子当作新的第一格
 * ------------------------------------------------------------------ */
static void on_select(Game *g, Pos p)
{
    if (!g->has_first) {
        g->first = p;
        g->has_first = 1;
        return;
    }

    if (board_is_adjacent(g->first, p)) {
        pending_a = g->first;
        pending_b = p;
        g->has_first = 0;
        g->phase = PH_CHECK;      /* run_phases 会接着往下走 */
    } else {
        g->first = p;             /* 重新选第一格 */
    }
}

/* ------------------------------------------------------------------
 * 走完一轮交换的状态机：
 *   PH_CHECK  保存快照 -> 交换动画 -> 交换 -> 有匹配才继续，否则恢复原状回到 PH_INPUT
 *   PH_SCAN   进入消除准备
 *   PH_CLEAR  清空队列，调用 match_resolve 做完整级联（分数累加在 round_score）
 *   PH_SETTLE 写日志、回合 +1、扣一步；判定过关/失败，回到 PH_INPUT
 * ------------------------------------------------------------------ */
static void run_phases(Game *g)
{
    int round_score;      /* match_resolve 内部累加的得分 */
    int cleared = 0;      /* match_resolve 返回的消除格子总数 */
    LogEntry e;

    while (g->phase != PH_OVER && g->phase != PH_INPUT) {
        switch (g->phase) {

        case PH_CHECK:
            /* 先保存"交换前"的棋盘与分数 */
            us_push(&g->undo, &g->board, g->score);

            /* 先播交换动画：此时棋盘还是交换前的状态，view 自己画中间帧 */
            view_animate_swap(&g->board, g->score, g->first, g->has_first,
                              pending_a, pending_b, 160);

            /* 动画播完再真正交换 */
            board_swap(&g->board, pending_a, pending_b);

            if (match_exists(&g->board)) {
                g->phase = PH_SCAN;            /* 交换有效 */
            } else {
                us_pop(&g->undo, &g->board, &g->score); /* 无效：恢复原状 */
                /* 换回去也播一次动画，让玩家看到"换过去又换回来" */
                view_animate_swap(&g->board, g->score, g->first, g->has_first,
                                  pending_a, pending_b, 160);
                g->phase = PH_INPUT;
                g->has_first = 0;
            }
            break;

        case PH_SCAN:
            g->phase = PH_CLEAR;
            break;

        case PH_CLEAR:
            q_clear(&g->q);
            round_score = 0;
            cleared = match_resolve(&g->board, &g->q, &round_score);
            g->score += round_score;
            g->phase = PH_SETTLE;
            break;

        case PH_SETTLE:
            e.turn    = g->turn;
            e.a       = pending_a;
            e.b       = pending_b;
            e.cleared = cleared;
            e.gain    = round_score;
            log_append(&g->log, e);          /* 日志满了返回 0，忽略即可 */
            g->turn++;

            /* 每次有效交换扣一步 */
            if (g->moves_left > 0)
                g->moves_left--;

            /* 判定：先看过关，再看步数用完 */
            if (g->score >= g->target) {
                g->state = ST_PASS;          /* 过关，等玩家选 下一关/重玩 */
            } else if (g->moves_left == 0) {
                g->state = ST_FAIL;          /* 步数用完，未达标 */
            }
            g->phase = PH_INPUT;
            break;

        default:
            g->phase = PH_INPUT;
            break;
        }
    }
}

/* ------------------------------------------------------------------
 * 吃掉一次输入，推进状态机
 * ------------------------------------------------------------------ */
void game_handle(Game *g, const Input *in)
{
    /* 过关/失败后：只处理选择类输入 */
    if (g->state != ST_PLAYING) {
        switch (in->type) {
        case IN_NEXT_LEVEL:
            if (g->level + 1 < LEVEL_COUNT)
                start_level(g, g->level + 1);   /* 进入下一关 */
            else
                g->phase = PH_OVER;             /* 全部通关，退出 */
            break;

        case IN_REPLAY:
            start_level(g, g->level);           /* 重玩本关 */
            break;

        case IN_NEW:
            new_game(g);                        /* 从第 1 关重新开始 */
            break;

        case IN_QUIT:
            g->phase = PH_OVER;
            break;

        default:
            break;
        }
        return;
    }

    switch (in->type) {

    case IN_SELECT:
        if (g->phase == PH_INPUT)
            on_select(g, in->a);
        break;

    case IN_UNDO:
        if (g->phase == PH_INPUT) {
            if (us_pop(&g->undo, &g->board, &g->score))
                g->has_first = 0;
        }
        break;

    case IN_QUIT:
        g->phase = PH_OVER;
        break;

    case IN_NEW:
        new_game(g);
        break;

    case IN_NEXT_LEVEL:   /* 游戏进行中收到这些选择，忽略 */
    case IN_REPLAY:
    case IN_NONE:
    default:
        break;
    }

    if (g->phase != PH_OVER && g->phase != PH_INPUT)
        run_phases(g);
}