#include <stdlib.h>
#include "log.h"

/* 清空日志：长度置 0，数据不需要清除 */
void log_init(ScoreLog *L)
{
    L->len = 0;
}

/* 追加一条记录；满了返回 0，追加成功返回 1 */
int log_append(ScoreLog *L, LogEntry e)
{
    if (L->len >= LOG_CAP)
        return 0;

    L->data[L->len] = e;
    L->len++;
    return 1;
}

/* 当前记录条数 */
int log_count(const ScoreLog *L)
{
    return L->len;
}

/* 取第 i 条记录；越界返回 NULL */
const LogEntry* log_get(const ScoreLog *L, int i)
{
    if (i < 0 || i >= L->len)
        return NULL;

    return &L->data[i];
}