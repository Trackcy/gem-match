#ifndef GAME_H
#define GAME_H
#include "board.h"
#include "queue.h"
#include "undo.h"
#include "log.h"
#include "input.h"

#define LEVEL_COUNT 3

typedef enum {
    PH_INPUT = 0,  /* 等待输入 */
    PH_CHECK,      /* 交换验证 */
    PH_SCAN,       /* 扫描匹配 */
    PH_CLEAR,      /* 消除 */
    PH_SETTLE,     /* 结算 */
    PH_OVER        /* 退出 */
} GamePhase;

/* 关卡状态：进行中 / 过关（等待选择） / 失败（步数用完未达标） */
typedef enum {
    ST_PLAYING = 0,
    ST_PASS,
    ST_FAIL
} LevelState;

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
    int level;      /* 当前关卡，0 起：0 = 第 1 关 */
    int target;     /* 本关目标分 */
    int moves_left; /* 剩余步数 */
    int moves_max;  /* 本关总步数 */
    LevelState state;
} Game;

/* 各关目标分与步数（定义在 game.c） */
extern const int LEVEL_TARGET[LEVEL_COUNT];
extern const int LEVEL_MOVES[LEVEL_COUNT];

void game_init(Game *g);
void game_handle(Game *g, const Input *in);   /* 吃掉一次输入，推进状态机 */
int  game_running(const Game *g);

#endif