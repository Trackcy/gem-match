#ifndef LOG_H
#define LOG_H
#include "board.h"

#define LOG_CAP 100

typedef struct {
    int turn;      /* 第几回合 */
    Pos a, b;      /* 本次交换的两个坐标 */
    int cleared;   /* 本次消除的格子数 */
    int gain;      /* 本次得分 */
} LogEntry;

typedef struct {
    LogEntry data[LOG_CAP];
    int len;
} ScoreLog;

void log_init(ScoreLog *L);
int  log_append(ScoreLog *L, LogEntry e);            /* 满了返回 0 */
int  log_count(const ScoreLog *L);
const LogEntry* log_get(const ScoreLog *L, int i);   /* 越界返回 NULL */

#endif
