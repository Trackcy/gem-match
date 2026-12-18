#include <string.h>
#include "undo.h"

/*
 * 撤销栈：每个元素保存一张“棋盘 + 分数”的完整快照。
 * 约定见 undo.h：
 *   - top 既是下一个可写位置，也是当前快照数量；
 *   - 栈满时 us_push 丢弃最旧的快照，再保存新快照；
 *   - 空栈时 us_pop 返回 0，并且不改动输出参数。
 */

void us_init(UndoStack *s)
{
    if (s == NULL)
        return;
    s->top = 0;
}

int us_push(UndoStack *s, const Board *b, int score)
{
    if (s == NULL || b == NULL)
        return 0;
    if (s->top < 0 || s->top > UNDO_DEPTH)
        return 0;

    if (s->top == UNDO_DEPTH) {
        /* 丢掉最旧的一张：data[1..UNDO_DEPTH-1] 前移一格。 */
        if (UNDO_DEPTH > 1) {
            memmove(&s->data[0], &s->data[1],
                    sizeof(Snapshot) * (size_t)(UNDO_DEPTH - 1));
        }
        s->top = UNDO_DEPTH - 1;
    }

    memcpy(s->data[s->top].cell, b->cell, sizeof(s->data[s->top].cell));
    s->data[s->top].score = score;
    s->top++;
    return 1;
}

int us_pop(UndoStack *s, Board *b, int *score)
{
    const Snapshot *snap;

    if (s == NULL || b == NULL || score == NULL)
        return 0;
    if (s->top <= 0 || s->top > UNDO_DEPTH)
        return 0;

    s->top--;
    snap = &s->data[s->top];
    memcpy(b->cell, snap->cell, sizeof(b->cell));
    *score = snap->score;
    return 1;
}

int us_empty(const UndoStack *s)
{
    if (s == NULL)
        return 1;
    return s->top == 0;
}
