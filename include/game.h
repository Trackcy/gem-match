#ifndef GAME_H
#define GAME_H
#include "board.h"
#include "queue.h"
#include "undo.h"
#include "log.h"
#include "input.h"

typedef enum {
    PH_INPUT = 0,  /* 等待输入 */
    PH_CHECK,      /* 交换验证 */
    PH_SCAN,       /* 扫描匹配 */
    PH_CLEAR,      /* 消除 */
    PH_SETTLE,     /* 结算 */
    PH_OVER        /* 退出 */
} GamePhase;

typedef struct {
    Board board;
    PosQueue q;
    UndoStack undo;
    ScoreLog log;
    int score;
    int turn;
    GamePhase phase;
    Pos first;      /* 已选中的第一个格子 */
    int has_first;  /* 是否已经选了第一个 */
} Game;

void game_init(Game *g);
void game_handle(Game *g, const Input *in);   /* 吃掉一次输入，推进状态机 */
int  game_running(const Game *g);

#endif
