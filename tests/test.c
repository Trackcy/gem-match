/*
 * gem-match 自动化测试
 *
 * 覆盖撤销栈、分数日志、棋盘、队列、匹配/级联和游戏控制器的接口测试。
 * 图形界面 view.c 不链接，需要通过手工测试验证。
 * 测试编号与 tests/TESTING.md 中的编号一一对应。
 *
 * 运行方式：在 Visual Studio 中打开 gem-match.sln，生成并运行 GemMatchTests；
 * 或直接运行生成目录下的 GemMatchTests.exe。全部通过时进程返回 0。
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "board.h"
#include "queue.h"
#include "match.h"
#include "undo.h"
#include "log.h"
#include "game.h"

static int g_cases_run;
static int g_cases_failed;
static long g_checks;
static long g_checks_failed;
static int g_case_failed;
static const char *g_current_id;
static const char *g_current_name;

#define CHECK(expr)                                                        \
    do {                                                                   \
        g_checks++;                                                        \
        if (!(expr)) {                                                     \
            g_checks_failed++;                                             \
            g_case_failed = 1;                                             \
            printf("       check failed at line %d: %s\n", __LINE__, #expr); \
            printf("       case %s: %s\n", g_current_id, g_current_name);  \
        }                                                                  \
    } while (0)

static void run_case(const char *id, const char *name, void (*fn)(void))
{
    g_current_id = id;
    g_current_name = name;
    g_case_failed = 0;

    fn();

    g_cases_run++;
    if (g_case_failed) {
        g_cases_failed++;
        printf("[FAIL] %s  %s\n", id, name);
    } else {
        printf("[PASS] %s  %s\n", id, name);
    }
}

/* ------------------------------------------------------------------ */
/* 测试辅助                                                            */
/* ------------------------------------------------------------------ */

/*
 * 给棋盘做标记。使用 0..GEMS-1 以内的值，但不同 marker 生成的棋盘互不相同。
 * 前若干格用五进制保存 marker，其余格用固定花纹填充。
 */
static void board_fill(Board *b, int marker)
{
    int r, c;
    int x = marker;

    for (r = 0; r < ROWS; r++) {
        for (c = 0; c < COLS; c++) {
            b->cell[r][c] = (r * 3 + c) % GEMS;
        }
    }

    for (c = 0; c < COLS; c++) {
        b->cell[0][c] = x % GEMS;
        x /= GEMS;
    }
}

static int boards_equal(const Board *a, const Board *b)
{
    return memcmp(a->cell, b->cell, sizeof(a->cell)) == 0;
}

static int pos_equal(Pos a, Pos b)
{
    return a.r == b.r && a.c == b.c;
}

static int adjacent_rc(int r1, int c1, int r2, int c2)
{
    Pos a;
    Pos b;

    a.r = r1;
    a.c = c1;
    b.r = r2;
    b.c = c2;
    return board_is_adjacent(a, b);
}

/*
 * 生成一个没有三连的固定盘面：(2*r + c) % GEMS。
 * 同一行相邻列的值相差 1，同一列相邻行的值相差 2，连续三个值都不同。
 * 测试需要确定的“空盘”或“无匹配盘”时都从这里开始。
 */
static void board_make_blank(Board *b)
{
    int r, c;

    for (r = 0; r < ROWS; r++) {
        for (c = 0; c < COLS; c++) {
            b->cell[r][c] = (2 * r + c) % GEMS;
        }
    }
}

static int board_has_no_empty(const Board *b)
{
    int r, c;

    for (r = 0; r < ROWS; r++) {
        for (c = 0; c < COLS; c++) {
            if (b->cell[r][c] == EMPTY)
                return 0;
        }
    }
    return 1;
}

static int board_all_valid_gems(const Board *b)
{
    int r, c;

    for (r = 0; r < ROWS; r++) {
        for (c = 0; c < COLS; c++) {
            if (b->cell[r][c] < 0 || b->cell[r][c] >= GEMS)
                return 0;
        }
    }
    return 1;
}

/* 确认一次 us_pop 成功，并且恢复的棋盘和分数与 expected 完全一致。 */
static void expect_undone_to(UndoStack *s, int marker, int expected_score)
{
    Board restored;
    Board expected;
    int got_score = -1;

    board_fill(&restored, 0);
    board_fill(&expected, marker);

    CHECK(us_pop(s, &restored, &got_score) == 1);
    CHECK(got_score == expected_score);
    CHECK(boards_equal(&restored, &expected));
}

/* ------------------------------------------------------------------ */
/* 撤销栈测试                                                          */
/* ------------------------------------------------------------------ */

static void test_u01_init_and_empty_pop(void)
{
    UndoStack s;
    Board b;
    Board before;
    int score = 12345;

    us_init(&s);
    board_fill(&b, 1);
    before = b;

    CHECK(us_empty(&s) == 1);
    CHECK(s.top == 0);
    CHECK(us_pop(&s, &b, &score) == 0);
    CHECK(score == 12345);
    CHECK(boards_equal(&b, &before));
    CHECK(us_empty(&s) == 1);
}

static void test_u02_single_push_pop(void)
{
    UndoStack s;
    Board source;
    Board restored;
    int score = 100;
    int got_score = -1;

    us_init(&s);
    board_fill(&source, 1);
    board_fill(&restored, 2);

    CHECK(us_push(&s, &source, score) == 1);
    CHECK(us_empty(&s) == 0);
    CHECK(s.top == 1);

    CHECK(us_pop(&s, &restored, &got_score) == 1);
    CHECK(got_score == 100);
    {
        Board expected;
        board_fill(&expected, 1);
        CHECK(boards_equal(&restored, &expected));
    }
    CHECK(us_empty(&s) == 1);
}

static void test_u03_lifo_order(void)
{
    UndoStack s;
    Board source;
    int i;

    us_init(&s);

    for (i = 1; i <= 3; i++) {
        board_fill(&source, i);
        CHECK(us_push(&s, &source, 100 + i) == 1);
    }
    CHECK(s.top == 3);

    expect_undone_to(&s, 3, 103);
    expect_undone_to(&s, 2, 102);
    expect_undone_to(&s, 1, 101);
    CHECK(us_empty(&s) == 1);
}

static void test_u04_capacity_keeps_all(void)
{
    UndoStack s;
    Board source;
    int i;

    us_init(&s);

    for (i = 1; i <= UNDO_DEPTH; i++) {
        board_fill(&source, i);
        CHECK(us_push(&s, &source, 100 + i) == 1);
    }
    CHECK(s.top == UNDO_DEPTH);

    for (i = UNDO_DEPTH; i >= 1; i--) {
        expect_undone_to(&s, i, 100 + i);
    }
    CHECK(us_empty(&s) == 1);
}

static void test_u05_full_discards_oldest(void)
{
    UndoStack s;
    Board source;
    Board failed;
    Board before_failed;
    int i;
    int score = -1;

    us_init(&s);

    for (i = 1; i <= UNDO_DEPTH + 1; i++) {
        board_fill(&source, i);
        CHECK(us_push(&s, &source, 100 + i) == 1);
    }

    /* 满栈替换后仍是 UNDO_DEPTH 张，最旧的第 1 张应被丢掉。 */
    CHECK(s.top == UNDO_DEPTH);
    CHECK(!us_empty(&s));

    for (i = UNDO_DEPTH + 1; i >= 2; i--) {
        expect_undone_to(&s, i, 100 + i);
    }

    CHECK(us_empty(&s) == 1);
    board_fill(&failed, 7);
    before_failed = failed;
    CHECK(us_pop(&s, &failed, &score) == 0);
    CHECK(score == -1);
    CHECK(boards_equal(&failed, &before_failed));
}

static void test_u06_push_copies_board(void)
{
    UndoStack s;
    Board source;
    Board restored;
    Board expected;
    int score = 777;
    int got_score = -1;

    us_init(&s);
    board_fill(&source, 4);
    CHECK(us_push(&s, &source, score) == 1);

    /* push 之后再改原棋盘，不能影响已经保存的快照。 */
    board_fill(&source, 5);
    board_fill(&restored, 0);
    board_fill(&expected, 4);

    CHECK(us_pop(&s, &restored, &got_score) == 1);
    CHECK(got_score == 777);
    CHECK(boards_equal(&restored, &expected));
}

static void test_u07_reinit_clears_stack(void)
{
    UndoStack s;
    Board source;
    Board out;
    int got_score = -1;

    us_init(&s);
    board_fill(&source, 6);
    CHECK(us_push(&s, &source, 66) == 1);
    CHECK(us_empty(&s) == 0);

    us_init(&s);
    CHECK(us_empty(&s) == 1);
    CHECK(s.top == 0);

    board_fill(&out, 0);
    CHECK(us_pop(&s, &out, &got_score) == 0);
    CHECK(got_score == -1);
}

static void test_u08_null_arguments_are_safe(void)
{
    UndoStack s;
    Board source;
    Board restored;
    Board expected;
    int score = 999;
    int got_score = -1;

    us_init(NULL);
    us_init(&s);
    board_fill(&source, 3);

    CHECK(us_empty(NULL) == 1);
    CHECK(us_push(NULL, &source, 1) == 0);
    CHECK(us_push(&s, NULL, 1) == 0);
    CHECK(us_empty(&s) == 1);
    CHECK(us_pop(NULL, &restored, &score) == 0);
    CHECK(score == 999);

    board_fill(&source, 3);
    CHECK(us_push(&s, &source, 30) == 1);

    /* 输出参数非法时不能偷走栈顶快照。 */
    board_fill(&restored, 0);
    CHECK(us_pop(&s, NULL, &score) == 0);
    CHECK(us_pop(&s, &restored, NULL) == 0);
    CHECK(us_empty(&s) == 0);
    CHECK(score == 999);

    board_fill(&expected, 3);
    CHECK(us_pop(&s, &restored, &got_score) == 1);
    CHECK(got_score == 30);
    CHECK(boards_equal(&restored, &expected));
}

static void run_undo_tests(void)
{
    run_case("U01", "init and empty-pop failure leave data unchanged",
             test_u01_init_and_empty_pop);
    run_case("U02", "single push/pop restores board and score",
             test_u02_single_push_pop);
    run_case("U03", "multiple snapshots are restored LIFO",
             test_u03_lifo_order);
    run_case("U04", "UNDO_DEPTH snapshots all fit",
             test_u04_capacity_keeps_all);
    run_case("U05", "push on a full stack discards only the oldest",
             test_u05_full_discards_oldest);
    run_case("U06", "push copies the board instead of keeping a pointer",
             test_u06_push_copies_board);
    run_case("U07", "re-init empties the stack",
             test_u07_reinit_clears_stack);
    run_case("U08", "null arguments fail safely",
             test_u08_null_arguments_are_safe);
}

/* ------------------------------------------------------------------ */
/* 分数日志测试（log.c 已由 D 提交）                                   */
/* ------------------------------------------------------------------ */

static LogEntry make_log_entry(int turn)
{
    LogEntry e;

    e.turn = turn;
    e.a.r = turn % ROWS;
    e.a.c = (turn * 2) % COLS;
    e.b.r = (turn + 1) % ROWS;
    e.b.c = (turn * 2 + 1) % COLS;
    e.cleared = turn + 2;
    e.gain = turn * 10;
    return e;
}

static int log_entries_equal(const LogEntry *a, const LogEntry *b)
{
    return a->turn == b->turn &&
           a->a.r == b->a.r && a->a.c == b->a.c &&
           a->b.r == b->b.r && a->b.c == b->b.c &&
           a->cleared == b->cleared &&
           a->gain == b->gain;
}

static void test_l01_init_and_bounds(void)
{
    ScoreLog L;

    log_init(&L);
    CHECK(log_count(&L) == 0);
    CHECK(log_get(&L, 0) == NULL);
    CHECK(log_get(&L, -1) == NULL);
    CHECK(log_get(&L, LOG_CAP) == NULL);
}

static void test_l02_append_and_read(void)
{
    ScoreLog L;
    LogEntry e1;
    LogEntry e2;
    const LogEntry *p;

    log_init(&L);
    e1 = make_log_entry(1);
    e2 = make_log_entry(2);

    CHECK(log_append(&L, e1) == 1);
    CHECK(log_append(&L, e2) == 1);
    CHECK(log_count(&L) == 2);

    p = log_get(&L, 0);
    CHECK(p != NULL);
    if (p != NULL)
        CHECK(log_entries_equal(p, &e1));

    p = log_get(&L, 1);
    CHECK(p != NULL);
    if (p != NULL)
        CHECK(log_entries_equal(p, &e2));

    CHECK(log_get(&L, 2) == NULL);
    CHECK(log_get(&L, -1) == NULL);
}

static void test_l03_capacity(void)
{
    ScoreLog L;
    LogEntry e;
    const LogEntry *p;
    int i;

    log_init(&L);
    for (i = 1; i <= LOG_CAP; i++) {
        e = make_log_entry(i);
        CHECK(log_append(&L, e) == 1);
    }
    CHECK(log_count(&L) == LOG_CAP);
    CHECK(log_append(&L, make_log_entry(LOG_CAP + 1)) == 0);
    CHECK(log_count(&L) == LOG_CAP);

    p = log_get(&L, LOG_CAP - 1);
    CHECK(p != NULL);
    if (p != NULL) {
        e = make_log_entry(LOG_CAP);
        CHECK(log_entries_equal(p, &e));
    }
    CHECK(log_get(&L, LOG_CAP) == NULL);
    CHECK(log_get(&L, -1) == NULL);
}

static void test_l04_reinit(void)
{
    ScoreLog L;
    LogEntry e;

    log_init(&L);
    e = make_log_entry(7);
    CHECK(log_append(&L, e) == 1);
    CHECK(log_count(&L) == 1);

    log_init(&L);
    CHECK(log_count(&L) == 0);
    CHECK(log_get(&L, 0) == NULL);
    CHECK(log_append(&L, e) == 1);
    CHECK(log_count(&L) == 1);
}

static void run_log_tests(void)
{
    run_case("L01", "log init and invalid indexes",
             test_l01_init_and_bounds);
    run_case("L02", "log append and read stored fields",
             test_l02_append_and_read);
    run_case("L03", "log capacity is LOG_CAP entries",
             test_l03_capacity);
    run_case("L04", "re-init clears the log",
             test_l04_reinit);
}

/* ------------------------------------------------------------------ */
/* 棋盘测试（board.c）                                                 */
/* ------------------------------------------------------------------ */

static void test_bd01_init_fills_board(void)
{
    Board b;
    int r, c;

    srand(1234);
    for (r = 0; r < ROWS; r++) {
        for (c = 0; c < COLS; c++) {
            b.cell[r][c] = EMPTY;
        }
    }

    board_init(&b);
    CHECK(board_all_valid_gems(&b) == 1);
    CHECK(board_has_no_empty(&b) == 1);

    /* 空指针防御属于扩展行为，至少不能崩溃。 */
    board_init(NULL);
}

static void test_bd02_bounds_and_cell_access(void)
{
    Board b;
    Board before;
    int old_value;
    int new_value;

    CHECK(board_in_range(0, 0) == 1);
    CHECK(board_in_range(ROWS - 1, COLS - 1) == 1);
    CHECK(board_in_range(-1, 0) == 0);
    CHECK(board_in_range(ROWS, 0) == 0);
    CHECK(board_in_range(0, -1) == 0);
    CHECK(board_in_range(0, COLS) == 0);

    board_make_blank(&b);
    old_value = board_get(&b, 0, 0);
    new_value = (old_value + 1) % GEMS;
    board_set(&b, 0, 0, new_value);
    CHECK(board_get(&b, 0, 0) == new_value);

    CHECK(board_get(&b, -1, 0) == EMPTY);
    CHECK(board_get(&b, ROWS, 0) == EMPTY);
    CHECK(board_get(&b, 0, -1) == EMPTY);
    CHECK(board_get(&b, 0, COLS) == EMPTY);
    CHECK(board_get(NULL, 0, 0) == EMPTY);

    before = b;
    board_set(&b, -1, 0, GEMS - 1);
    board_set(&b, ROWS, 0, GEMS - 1);
    board_set(&b, 0, -1, GEMS - 1);
    board_set(&b, 0, COLS, GEMS - 1);
    CHECK(boards_equal(&b, &before));
    board_set(NULL, 0, 0, 0);

    board_set(&b, ROWS - 1, COLS - 1, GEMS - 1);
    CHECK(board_get(&b, ROWS - 1, COLS - 1) == GEMS - 1);
}

static void test_bd03_adjacency(void)
{
    CHECK(adjacent_rc(0, 0, 0, 1) == 1);
    CHECK(adjacent_rc(0, 0, 1, 0) == 1);
    CHECK(adjacent_rc(ROWS - 1, COLS - 1, ROWS - 1, COLS - 2) == 1);
    CHECK(adjacent_rc(ROWS - 1, COLS - 1, ROWS - 2, COLS - 1) == 1);

    CHECK(adjacent_rc(0, 0, 0, 0) == 0);
    CHECK(adjacent_rc(0, 0, 1, 1) == 0);
    CHECK(adjacent_rc(0, 0, 0, 2) == 0);
    CHECK(adjacent_rc(0, 0, 2, 0) == 0);
    CHECK(adjacent_rc(0, COLS - 1, 1, 0) == 0);

    CHECK(adjacent_rc(-1, 0, 0, 0) == 0);
    CHECK(adjacent_rc(ROWS - 1, 0, ROWS, 0) == 0);
    CHECK(adjacent_rc(0, -1, 0, 0) == 0);
    CHECK(adjacent_rc(0, COLS - 1, 0, COLS) == 0);
}

static void test_bd04_swap_and_boundaries(void)
{
    Pos pairs[4][2] = {
        {{0, 0}, {0, 1}},
        {{ROWS - 1, COLS - 1}, {ROWS - 1, COLS - 2}},
        {{0, 0}, {1, 0}},
        {{0, COLS - 1}, {1, COLS - 1}}
    };
    Pos bad[4] = {{-1, 0}, {ROWS, 0}, {0, -1}, {0, COLS}};
    Board original;
    Board b;
    Board expected;
    int k;

    board_make_blank(&original);

    /* 四个方向的边界位置都只交换指定两格，其他格完全不变。 */
    for (k = 0; k < 4; k++) {
        Pos p = pairs[k][0];
        Pos q = pairs[k][1];
        int tmp;

        b = original;
        expected = original;
        board_swap(&b, p, q);
        tmp = expected.cell[p.r][p.c];
        expected.cell[p.r][p.c] = expected.cell[q.r][q.c];
        expected.cell[q.r][q.c] = tmp;
        CHECK(boards_equal(&b, &expected));
    }

    /* 同一格交换应保持棋盘不变。 */
    b = original;
    board_swap(&b, pairs[0][0], pairs[0][0]);
    CHECK(boards_equal(&b, &original));

    /* 越界坐标的调用不能改动棋盘。 */
    for (k = 0; k < 4; k++) {
        b = original;
        board_swap(&b, pairs[0][0], bad[k]);
        CHECK(boards_equal(&b, &original));
    }
    board_swap(NULL, pairs[0][0], pairs[0][1]);
}

static void test_bd05_collapse_packs_and_refills(void)
{
    const int pattern[ROWS] = {
        EMPTY, EMPTY, 3, EMPTY, 4, EMPTY, 1, 2
    };
    const int bottom[4] = {3, 4, 1, 2};
    Board base;
    Board b;
    int r, c;
    int i;

    srand(4321);
    board_make_blank(&base);
    for (r = 0; r < ROWS; r++) {
        board_set(&base, r, 0, pattern[r]);
        board_set(&base, r, 1, EMPTY);
    }
    b = base;

    board_collapse(&b);

    CHECK(board_has_no_empty(&b) == 1);
    CHECK(board_all_valid_gems(&b) == 1);
    for (i = 0; i < 4; i++) {
        CHECK(b.cell[ROWS - 4 + i][0] == bottom[i]);
    }
    for (r = 0; r < ROWS; r++) {
        for (c = 2; c < COLS; c++) {
            CHECK(b.cell[r][c] == base.cell[r][c]);
        }
    }
    board_collapse(NULL);
}

static void test_bd06_collapse_full_board_unchanged(void)
{
    Board b;
    Board before;

    srand(8765);
    board_make_blank(&b);
    before = b;
    board_collapse(&b);
    CHECK(boards_equal(&b, &before));
    CHECK(board_has_no_empty(&b) == 1);
}

static void run_board_tests(void)
{
    run_case("BD01", "board_init fills the board with valid gems",
             test_bd01_init_fills_board);
    run_case("BD02", "in-range checks and safe cell access",
             test_bd02_bounds_and_cell_access);
    run_case("BD03", "orthogonal adjacency incl. borders",
             test_bd03_adjacency);
    run_case("BD04", "swap works at all borders and rejects invalid cells",
             test_bd04_swap_and_boundaries);
    run_case("BD05", "collapse packs each column and refills the top",
             test_bd05_collapse_packs_and_refills);
    run_case("BD06", "collapse leaves a full board unchanged",
             test_bd06_collapse_full_board_unchanged);
}

/* ------------------------------------------------------------------ */
/* 队列测试（queue.c）                                                 */
/* ------------------------------------------------------------------ */

static Pos pos_from_index(int index)
{
    Pos p;

    p.r = (index / COLS) % ROWS;
    p.c = index % COLS;
    return p;
}

static void test_q01_fifo_order(void)
{
    PosQueue q;
    Pos out;
    Pos p[3] = {{1, 2}, {3, 4}, {5, 6}};
    int i;

    q_init(&q);
    CHECK(q_empty(&q) == 1);
    CHECK(q.count == 0);

    for (i = 0; i < 3; i++) {
        CHECK(q_push(&q, p[i]) == 1);
    }
    CHECK(q_empty(&q) == 0);
    CHECK(q.count == 3);

    for (i = 0; i < 3; i++) {
        CHECK(q_pop(&q, &out) == 1);
        CHECK(pos_equal(out, p[i]));
    }
    CHECK(q_empty(&q) == 1);
    CHECK(q_pop(&q, &out) == 0);
}

static void test_q02_empty_pop(void)
{
    PosQueue q;
    Pos out;

    out.r = 9;
    out.c = 9;
    q_init(&q);
    CHECK(q_pop(&q, &out) == 0);
    CHECK(out.r == 9 && out.c == 9);
    CHECK(q_empty(&q) == 1);
}

static void test_q03_capacity(void)
{
    PosQueue q;
    Pos p;
    Pos out;
    Pos extra;
    int r, c;

    q_init(&q);
    for (r = 0; r < ROWS; r++) {
        for (c = 0; c < COLS; c++) {
            p.r = r;
            p.c = c;
            CHECK(q_push(&q, p) == 1);
        }
    }
    CHECK(q.count == QCAP);
    CHECK(q_empty(&q) == 0);

    extra.r = 0;
    extra.c = 0;
    CHECK(q_push(&q, extra) == 0);
    CHECK(q.count == QCAP);

    CHECK(q_pop(&q, &out) == 1);
    CHECK(pos_equal(out, pos_from_index(0)));
    CHECK(q_push(&q, extra) == 1);
    CHECK(q.count == QCAP);
}

static void test_q04_contains_and_clear(void)
{
    PosQueue q;
    Pos p1 = {2, 3};
    Pos p2 = {4, 5};
    Pos p3 = {1, 1};

    q_init(&q);
    CHECK(q_push(&q, p1) == 1);
    CHECK(q_push(&q, p2) == 1);
    CHECK(q_contains(&q, p1) == 1);
    CHECK(q_contains(&q, p2) == 1);
    CHECK(q_contains(&q, p3) == 0);

    q_clear(&q);
    CHECK(q_empty(&q) == 1);
    CHECK(q.count == 0);
    CHECK(q_contains(&q, p1) == 0);
    CHECK(q_push(&q, p3) == 1);
    CHECK(q_contains(&q, p3) == 1);
}

static void test_q05_circular_wrap(void)
{
    PosQueue q;
    Pos out;
    int i;

    q_init(&q);
    for (i = 0; i < 40; i++) {
        CHECK(q_push(&q, pos_from_index(i)) == 1);
    }
    for (i = 0; i < 20; i++) {
        CHECK(q_pop(&q, &out) == 1);
        CHECK(pos_equal(out, pos_from_index(i)));
    }
    for (i = 40; i < QCAP; i++) {
        CHECK(q_push(&q, pos_from_index(i)) == 1);
    }
    for (i = 0; i < 20; i++) {
        CHECK(q_push(&q, pos_from_index(i)) == 1);
    }
    CHECK(q.count == QCAP);

    for (i = 20; i < 40; i++) {
        CHECK(q_pop(&q, &out) == 1);
        CHECK(pos_equal(out, pos_from_index(i)));
    }
    for (i = 40; i < QCAP; i++) {
        CHECK(q_pop(&q, &out) == 1);
        CHECK(pos_equal(out, pos_from_index(i)));
    }
    for (i = 0; i < 20; i++) {
        CHECK(q_pop(&q, &out) == 1);
        CHECK(pos_equal(out, pos_from_index(i)));
    }
    CHECK(q_empty(&q) == 1);
}

static void test_q06_null_arguments_are_safe(void)
{
    PosQueue q;
    Pos p = {0, 0};
    Pos out = {7, 7};

    q_init(&q);
    q_init(NULL);
    q_clear(NULL);
    CHECK(q_empty(NULL) == 1);
    CHECK(q_push(NULL, p) == 0);
    CHECK(q_pop(NULL, &out) == 0);
    CHECK(q_contains(NULL, p) == 0);
}

static void run_queue_tests(void)
{
    run_case("Q01", "FIFO push/pop order",
             test_q01_fifo_order);
    run_case("Q02", "pop on an empty queue returns 0",
             test_q02_empty_pop);
    run_case("Q03", "queue capacity is QCAP",
             test_q03_capacity);
    run_case("Q04", "contains, clear and reuse",
             test_q04_contains_and_clear);
    run_case("Q05", "circular queue wrap-around order",
             test_q05_circular_wrap);
    run_case("Q06", "queue null arguments are safe",
             test_q06_null_arguments_are_safe);
}

/* ------------------------------------------------------------------ */
/* 匹配与级联测试（match.c）                                           */
/* ------------------------------------------------------------------ */

static void test_m01_match_has_at(void)
{
    Board blank;
    Board b;

    board_make_blank(&blank);
    CHECK(match_exists(&blank) == 0);
    CHECK(match_has_at(&blank, 3, 3) == 0);

    /* 两个连续同色不算匹配。 */
    b = blank;
    board_set(&b, 3, 3, 0);
    board_set(&b, 3, 4, 0);
    CHECK(match_has_at(&b, 3, 3) == 0);
    CHECK(match_has_at(&b, 3, 4) == 0);
    CHECK(match_exists(&b) == 0);

    /* 横向三个同色。 */
    b = blank;
    board_set(&b, 2, 1, 0);
    board_set(&b, 2, 2, 0);
    board_set(&b, 2, 3, 0);
    CHECK(match_has_at(&b, 2, 1) == 1);
    CHECK(match_has_at(&b, 2, 2) == 1);
    CHECK(match_has_at(&b, 2, 3) == 1);
    CHECK(match_has_at(&b, 2, 0) == 0);
    CHECK(match_has_at(&b, 2, 4) == 0);
    CHECK(match_has_at(&b, -1, 0) == 0);
    CHECK(match_has_at(&b, ROWS, 0) == 0);
    CHECK(match_exists(&b) == 1);

    /* 中间变成空格后不再构成匹配。 */
    board_set(&b, 2, 2, EMPTY);
    CHECK(match_has_at(&b, 2, 2) == 0);
    CHECK(match_has_at(&b, 2, 1) == 0);
    CHECK(match_has_at(&b, 2, 3) == 0);
    CHECK(match_exists(&b) == 0);

    /* 横向长度 5，边界外一格不能算进去。 */
    b = blank;
    board_set(&b, 5, 0, 3);
    for (int c = 1; c <= 5; c++)
        board_set(&b, 5, c, 0);
    for (int c = 1; c <= 5; c++)
        CHECK(match_has_at(&b, 5, c) == 1);
    CHECK(match_has_at(&b, 5, 0) == 0);
    CHECK(match_has_at(&b, 5, 6) == 0);

    /* 纵向三个同色。 */
    b = blank;
    board_set(&b, 1, 6, 3);
    board_set(&b, 2, 6, 3);
    board_set(&b, 3, 6, 3);
    CHECK(match_has_at(&b, 1, 6) == 1);
    CHECK(match_has_at(&b, 2, 6) == 1);
    CHECK(match_has_at(&b, 3, 6) == 1);
    CHECK(match_has_at(&b, 0, 6) == 0);
    CHECK(match_has_at(&b, 4, 6) == 0);
    CHECK(match_exists(&b) == 1);

    /* 只有斜向三个同色不算匹配。 */
    b = blank;
    board_set(&b, 2, 2, 1);
    board_set(&b, 3, 3, 1);
    board_set(&b, 4, 4, 1);
    CHECK(match_exists(&b) == 0);
    CHECK(match_has_at(&b, 3, 3) == 0);
}

static void test_m02_match_exists_is_read_only(void)
{
    Board b;
    Board before;

    board_make_blank(&b);
    before = b;
    CHECK(match_exists(&b) == 0);
    CHECK(boards_equal(&b, &before));
    CHECK(match_exists(NULL) == 0);

    board_set(&b, 2, 1, 0);
    board_set(&b, 2, 2, 0);
    board_set(&b, 2, 3, 0);
    before = b;
    CHECK(match_exists(&b) == 1);
    CHECK(boards_equal(&b, &before));

    board_set(&b, 2, 2, 1);
    CHECK(match_exists(&b) == 0);
}

static void test_m03_cross_match_dedup(void)
{
    Pos cells[5] = {
        {3, 2}, {3, 3}, {3, 4}, {2, 3}, {4, 3}
    };
    Pos not_included[2] = {{3, 1}, {1, 3}};
    Board b;
    PosQueue q;
    int i;

    board_make_blank(&b);
    for (i = 0; i < 5; i++) {
        board_set(&b, cells[i].r, cells[i].c, 4);
    }

    CHECK(match_exists(&b) == 1);
    CHECK(match_has_at(&b, 3, 3) == 1);

    q_init(&q);
    CHECK(match_collect(&b, &q) == 5);
    CHECK(q.count == 5);
    for (i = 0; i < 5; i++) {
        CHECK(q_contains(&q, cells[i]) == 1);
    }
    CHECK(q_contains(&q, not_included[0]) == 0);
    CHECK(q_contains(&q, not_included[1]) == 0);
}

/*
 * 构造一个能保证触发第二轮级联的盘面：
 *   第 1 轮：第 1 列 (5,1)(6,1)(7,1) 三个 1 消除；
 *   下落之后：第 7 行 (7,0)(7,1)(7,2)(7,3) 至少构成四个 2。
 * 所以无论补入的随机宝石是什么，至少会再消除一轮。
 */
static void test_m04_cascade_and_scoring(void)
{
    Board b;
    PosQueue q;
    int score = 7;
    int cleared;

    board_make_blank(&b);
    board_set(&b, 7, 0, 2);
    board_set(&b, 4, 1, 2);
    board_set(&b, 5, 1, 1);
    board_set(&b, 6, 1, 1);
    board_set(&b, 7, 1, 1);
    board_set(&b, 7, 2, 2);

    CHECK(match_exists(&b) == 1);
    q_init(&q);
    CHECK(match_collect(&b, &q) == 3);
    CHECK(q_contains(&q, (Pos){5, 1}) == 1);
    CHECK(q_contains(&q, (Pos){6, 1}) == 1);
    CHECK(q_contains(&q, (Pos){7, 1}) == 1);
    q_clear(&q);

    srand(20261218);
    cleared = match_resolve(&b, &q, &score);

    CHECK(cleared >= 7);
    CHECK(score > 7 + 10 * cleared);
    CHECK(q_empty(&q) == 1);
    CHECK(board_has_no_empty(&b) == 1);
    CHECK(board_all_valid_gems(&b) == 1);
    CHECK(match_exists(&b) == 0);
}

static void test_m05_no_match_is_noop(void)
{
    Board b;
    Board before;
    PosQueue q;
    int score = 42;
    int cleared;

    board_make_blank(&b);
    before = b;
    q_init(&q);
    cleared = match_resolve(&b, &q, &score);
    CHECK(cleared == 0);
    CHECK(score == 42);
    CHECK(boards_equal(&b, &before));
    CHECK(q_empty(&q) == 1);

    q_init(&q);
    CHECK(match_collect(&b, &q) == 0);
    CHECK(q_empty(&q) == 1);
}

static void test_m06_long_runs_are_collected_completely(void)
{
    Board b;
    PosQueue q;
    int c;

    /* 横向 4 连：第 2 行第 1～4 列是 4 个同色宝石。 */
    board_make_blank(&b);
    for (c = 1; c <= 4; c++)
        board_set(&b, 2, c, 3);
    q_init(&q);
    CHECK(match_collect(&b, &q) == 4);
    CHECK(q.count == 4);
    for (c = 1; c <= 4; c++) {
        Pos p = {2, c};
        CHECK(q_contains(&q, p) == 1);
    }

    /* 纵向 4 连：第 6 列第 1～4 行是 4 个同色宝石。 */
    board_make_blank(&b);
    for (c = 1; c <= 4; c++)
        board_set(&b, c, 6, 4);
    q_init(&q);
    CHECK(match_collect(&b, &q) == 4);
    CHECK(q.count == 4);
    for (c = 1; c <= 4; c++) {
        Pos p = {c, 6};
        CHECK(q_contains(&q, p) == 1);
    }

    /* 横向 5 连也必须全部入队，不能只取前三个。 */
    board_make_blank(&b);
    board_set(&b, 5, 0, 3);
    for (c = 1; c <= 5; c++)
        board_set(&b, 5, c, 0);
    q_init(&q);
    CHECK(match_collect(&b, &q) == 5);
    CHECK(q.count == 5);
    for (c = 1; c <= 5; c++) {
        Pos p = {5, c};
        CHECK(q_contains(&q, p) == 1);
    }
}

/*
 * L 形的 4 个同色格不是同一条直线：
 *   (4,1) 是横向三连 (5,1)(5,2)(5,3) 上方的拐角格。
 * 纵向只有 (4,1)(5,1) 两个，因此只应消除横向的 3 个。
 */
static void test_m07_l_shape_only_matches_its_three_run(void)
{
    Board b;
    PosQueue q;
    Pos branch = {4, 1};

    board_make_blank(&b);
    board_set(&b, 5, 0, 3);
    board_set(&b, 5, 1, 0);
    board_set(&b, 5, 2, 0);
    board_set(&b, 5, 3, 0);
    board_set(&b, 4, 1, 0);

    CHECK(match_has_at(&b, 4, 1) == 0);
    q_init(&q);
    CHECK(match_collect(&b, &q) == 3);
    CHECK(q_contains(&q, branch) == 0);
}

static void run_match_tests(void)
{
    run_case("M01", "match_has_at detects horizontal/vertical runs of 3+",
             test_m01_match_has_at);
    run_case("M02", "match_exists is a read-only whole-board check",
             test_m02_match_exists_is_read_only);
    run_case("M03", "cross match is collected once per cell",
             test_m03_cross_match_dedup);
    run_case("M04", "guaranteed multi-round cascade and score accumulation",
             test_m04_cascade_and_scoring);
    run_case("M05", "resolving a board with no match changes nothing",
             test_m05_no_match_is_noop);
    run_case("M06", "runs of 4 and 5 are collected completely",
             test_m06_long_runs_are_collected_completely);
    run_case("M07", "an L-shaped fourth gem is not part of a straight run",
             test_m07_l_shape_only_matches_its_three_run);
}

/* ------------------------------------------------------------------ */
/* 游戏控制器测试（game.c）                                            */
/* ------------------------------------------------------------------ */

static void game_load_level(Game *g, const Board *fixture,
                            int level, int target, int moves_left)
{
    g->board = *fixture;
    q_init(&g->q);
    us_init(&g->undo);
    log_init(&g->log);
    g->score = 0;
    g->turn = 1;
    g->phase = PH_INPUT;
    g->first.r = 0;
    g->first.c = 0;
    g->has_first = 0;
    g->level = level;
    g->target = target;
    g->moves_left = moves_left;
    g->moves_max = moves_left;
    g->state = ST_PLAYING;
}

static void game_load_board(Game *g, const Board *fixture)
{
    game_load_level(g, fixture, 0, LEVEL_TARGET[0], LEVEL_MOVES[0]);
}

static void game_send(Game *g, InputType type, int r, int c)
{
    Input in;

    in.type = type;
    in.a.r = r;
    in.a.c = c;
    game_handle(g, &in);
}

static void board_make_valid_swap_fixture(Board *b)
{
    board_make_blank(b);
    board_set(b, 0, 2, 0);
    board_set(b, 0, 3, 0);
}

static void test_g01_game_init(void)
{
    Game g;

    srand(2468);
    game_init(&g);

    CHECK(game_running(&g) == 1);
    CHECK(g.phase == PH_INPUT);
    CHECK(g.turn == 1);
    CHECK(g.score == 0);
    CHECK(g.has_first == 0);
    CHECK(g.level == 0);
    CHECK(g.target == LEVEL_TARGET[0]);
    CHECK(g.moves_left == LEVEL_MOVES[0]);
    CHECK(g.moves_max == LEVEL_MOVES[0]);
    CHECK(g.state == ST_PLAYING);
    CHECK(q_empty(&g.q) == 1);
    CHECK(us_empty(&g.undo) == 1);
    CHECK(log_count(&g.log) == 0);
    CHECK(match_exists(&g.board) == 0);
    CHECK(board_has_no_empty(&g.board) == 1);
    CHECK(board_all_valid_gems(&g.board) == 1);
}

static void test_g02_invalid_swap_restores_board(void)
{
    Board blank;
    Board before;
    Game g;
    int old_moves;

    board_make_blank(&blank);
    before = blank;
    game_load_board(&g, &blank);
    old_moves = g.moves_left;

    game_send(&g, IN_SELECT, 0, 0);
    CHECK(g.has_first == 1);
    CHECK(pos_equal(g.first, (Pos){0, 0}));
    CHECK(g.phase == PH_INPUT);
    CHECK(g.score == 0);

    game_send(&g, IN_SELECT, 0, 1);
    CHECK(g.phase == PH_INPUT);
    CHECK(g.has_first == 0);
    CHECK(boards_equal(&g.board, &before));
    CHECK(g.score == 0);
    CHECK(log_count(&g.log) == 0);
    CHECK(us_empty(&g.undo) == 1);
    CHECK(q_empty(&g.q) == 1);
    CHECK(g.turn == 1);
    CHECK(g.moves_left == old_moves);
    CHECK(g.state == ST_PLAYING);
}

static void test_g03_valid_swap_advances_turn(void)
{
    Board fixture;
    Game g;
    const LogEntry *entry;
    int old_turn;
    int old_moves;

    board_make_valid_swap_fixture(&fixture);
    CHECK(match_exists(&fixture) == 0);
    game_load_board(&g, &fixture);
    old_turn = g.turn;
    old_moves = g.moves_left;

    game_send(&g, IN_SELECT, 0, 0);
    CHECK(g.has_first == 1);
    game_send(&g, IN_SELECT, 0, 1);

    CHECK(g.phase == PH_INPUT);
    CHECK(g.has_first == 0);
    CHECK(g.turn == old_turn + 1);
    CHECK(g.score > 0);
    CHECK(g.moves_left == old_moves - 1);
    CHECK(g.state == ST_PLAYING);
    CHECK(log_count(&g.log) == 1);
    CHECK(g.undo.top == 1);
    CHECK(q_empty(&g.q) == 1);
    CHECK(match_exists(&g.board) == 0);
    CHECK(board_has_no_empty(&g.board) == 1);
    CHECK(board_all_valid_gems(&g.board) == 1);
    CHECK(memcmp(g.undo.data[0].cell, fixture.cell, sizeof(fixture.cell)) == 0);
    CHECK(g.undo.data[0].score == 0);

    entry = log_get(&g.log, 0);
    CHECK(entry != NULL);
    if (entry != NULL) {
        CHECK(entry->turn == old_turn);
        CHECK(pos_equal(entry->a, (Pos){0, 0}));
        CHECK(pos_equal(entry->b, (Pos){0, 1}));
        CHECK(entry->cleared >= 3);
        CHECK(entry->gain == g.score);
    }
}

static void test_g04_boundary_swaps_do_not_overflow(void)
{
    const int pairs[4][4] = {
        {0, 0, 0, 1},
        {ROWS - 1, COLS - 1, ROWS - 1, COLS - 2},
        {0, 0, 1, 0},
        {0, COLS - 1, 1, COLS - 1}
    };
    int k;

    for (k = 0; k < 4; k++) {
        Board blank;
        Board before;
        Game g;
        int old_moves;

        board_make_blank(&blank);
        before = blank;
        game_load_board(&g, &blank);
        old_moves = g.moves_left;
        game_send(&g, IN_SELECT, pairs[k][0], pairs[k][1]);
        game_send(&g, IN_SELECT, pairs[k][2], pairs[k][3]);

        CHECK(g.phase == PH_INPUT);
        CHECK(g.has_first == 0);
        CHECK(boards_equal(&g.board, &before));
        CHECK(g.score == 0);
        CHECK(log_count(&g.log) == 0);
        CHECK(us_empty(&g.undo) == 1);
        CHECK(g.turn == 1);
        CHECK(g.moves_left == old_moves);
        CHECK(g.state == ST_PLAYING);
    }
}

static void test_g05_undo_restores_previous_turn(void)
{
    Board fixture;
    Board before;
    Board after_undo;
    Game g;
    int score_after_undo;

    board_make_valid_swap_fixture(&fixture);
    before = fixture;
    game_load_board(&g, &fixture);

    game_send(&g, IN_SELECT, 0, 0);
    game_send(&g, IN_SELECT, 0, 1);
    CHECK(g.undo.top == 1);

    game_send(&g, IN_UNDO, -1, -1);
    after_undo = g.board;
    score_after_undo = g.score;
    CHECK(boards_equal(&g.board, &before));
    CHECK(g.score == 0);
    CHECK(us_empty(&g.undo) == 1);
    CHECK(g.has_first == 0);
    CHECK(g.phase == PH_INPUT);

    /* 对空撤销栈再撤销一次：返回输入态，数据不变。 */
    game_send(&g, IN_UNDO, -1, -1);
    CHECK(boards_equal(&g.board, &after_undo));
    CHECK(g.score == score_after_undo);
    CHECK(us_empty(&g.undo) == 1);
    CHECK(g.phase == PH_INPUT);
}

static void test_g06_new_game_and_quit(void)
{
    Board fixture;
    Game g;

    board_make_valid_swap_fixture(&fixture);
    game_load_level(&g, &fixture, 1, LEVEL_TARGET[1], LEVEL_MOVES[1]);
    game_send(&g, IN_SELECT, 0, 0);
    game_send(&g, IN_SELECT, 0, 1);
    CHECK(g.phase == PH_INPUT);

    game_send(&g, IN_NEW, -1, -1);
    CHECK(g.phase == PH_INPUT);
    CHECK(g.turn == 1);
    CHECK(g.score == 0);
    CHECK(g.has_first == 0);
    CHECK(g.level == 0);
    CHECK(g.target == LEVEL_TARGET[0]);
    CHECK(g.moves_left == LEVEL_MOVES[0]);
    CHECK(g.moves_max == LEVEL_MOVES[0]);
    CHECK(g.state == ST_PLAYING);
    CHECK(log_count(&g.log) == 0);
    CHECK(us_empty(&g.undo) == 1);
    CHECK(q_empty(&g.q) == 1);
    CHECK(match_exists(&g.board) == 0);
    CHECK(board_has_no_empty(&g.board) == 1);
    CHECK(board_all_valid_gems(&g.board) == 1);

    game_send(&g, IN_QUIT, -1, -1);
    CHECK(g.phase == PH_OVER);
    CHECK(game_running(&g) == 0);
}

static void test_g07_valid_swap_forming_four_run(void)
{
    Board fixture;
    Game g;
    const LogEntry *entry;

    /*
     * 交换 (0,1) 和 (1,1)：
     * 交换前第 0 行为 4 1 4 4 1 ...，第 1 行第 1 列是 4；
     * 交换后第 0 行第 0～3 列变成 4 4 4 4，形成直线四连。
     */
    board_make_blank(&fixture);
    board_set(&fixture, 0, 0, 4);
    board_set(&fixture, 0, 1, 1);
    board_set(&fixture, 0, 2, 4);
    board_set(&fixture, 0, 3, 4);
    board_set(&fixture, 0, 4, 1);
    board_set(&fixture, 1, 1, 4);
    CHECK(match_exists(&fixture) == 0);

    game_load_board(&g, &fixture);
    game_send(&g, IN_SELECT, 0, 1);
    game_send(&g, IN_SELECT, 1, 1);

    CHECK(g.phase == PH_INPUT);
    CHECK(g.turn == 2);
    CHECK(log_count(&g.log) == 1);
    entry = log_get(&g.log, 0);
    CHECK(entry != NULL);
    if (entry != NULL) {
        CHECK(entry->cleared >= 4);
        CHECK(entry->gain == g.score);
        CHECK(entry->gain >= 40);
    }
    CHECK(match_exists(&g.board) == 0);
    CHECK(board_has_no_empty(&g.board) == 1);
    CHECK(board_all_valid_gems(&g.board) == 1);
}

static void test_g08_pass_and_next_level(void)
{
    Board fixture;
    Game g;

    board_make_valid_swap_fixture(&fixture);
    game_load_level(&g, &fixture, 0, 1, 5);

    game_send(&g, IN_SELECT, 0, 0);
    game_send(&g, IN_SELECT, 0, 1);

    CHECK(g.phase == PH_INPUT);
    CHECK(g.score >= 1);
    CHECK(g.moves_left == 4);
    CHECK(g.state == ST_PASS);
    CHECK(game_running(&g) == 1);

    {
        Board passed_board = g.board;
        game_send(&g, IN_SELECT, 0, 0);
        CHECK(boards_equal(&g.board, &passed_board));
        CHECK(g.has_first == 0);
        CHECK(g.state == ST_PASS);
    }

    game_send(&g, IN_NEXT_LEVEL, -1, -1);
    CHECK(g.level == 1);
    CHECK(g.target == LEVEL_TARGET[1]);
    CHECK(g.moves_left == LEVEL_MOVES[1]);
    CHECK(g.moves_max == LEVEL_MOVES[1]);
    CHECK(g.state == ST_PLAYING);
    CHECK(g.phase == PH_INPUT);
    CHECK(g.score == 0);
    CHECK(g.turn == 1);
    CHECK(log_count(&g.log) == 0);
    CHECK(us_empty(&g.undo) == 1);
    CHECK(q_empty(&g.q) == 1);
    CHECK(match_exists(&g.board) == 0);
    CHECK(board_has_no_empty(&g.board) == 1);
    CHECK(board_all_valid_gems(&g.board) == 1);
}

static void test_g09_fail_and_replay_level(void)
{
    Board fixture;
    Board failed_board;
    Game g;

    board_make_valid_swap_fixture(&fixture);
    game_load_level(&g, &fixture, 0, 1000000000, 1);

    game_send(&g, IN_SELECT, 0, 0);
    game_send(&g, IN_SELECT, 0, 1);

    CHECK(g.phase == PH_INPUT);
    CHECK(g.score < g.target);
    CHECK(g.moves_left == 0);
    CHECK(g.state == ST_FAIL);
    CHECK(game_running(&g) == 1);

    failed_board = g.board;
    game_send(&g, IN_SELECT, 0, 0);
    CHECK(boards_equal(&g.board, &failed_board));
    CHECK(g.has_first == 0);
    CHECK(g.state == ST_FAIL);

    game_send(&g, IN_REPLAY, -1, -1);
    CHECK(g.level == 0);
    CHECK(g.target == LEVEL_TARGET[0]);
    CHECK(g.moves_left == LEVEL_MOVES[0]);
    CHECK(g.moves_max == LEVEL_MOVES[0]);
    CHECK(g.state == ST_PLAYING);
    CHECK(g.phase == PH_INPUT);
    CHECK(g.score == 0);
    CHECK(g.turn == 1);
    CHECK(log_count(&g.log) == 0);
    CHECK(us_empty(&g.undo) == 1);
    CHECK(q_empty(&g.q) == 1);
    CHECK(match_exists(&g.board) == 0);
    CHECK(board_has_no_empty(&g.board) == 1);
    CHECK(board_all_valid_gems(&g.board) == 1);
}

static void test_g10_final_level_ends_game(void)
{
    Board fixture;
    Game g;

    board_make_valid_swap_fixture(&fixture);
    game_load_level(&g, &fixture, LEVEL_COUNT - 1, 1, 5);

    /* 仍在进行时，跳过/重玩类输入不能改变进度。 */
    game_send(&g, IN_NEXT_LEVEL, -1, -1);
    game_send(&g, IN_REPLAY, -1, -1);
    CHECK(g.level == LEVEL_COUNT - 1);
    CHECK(g.score == 0);
    CHECK(g.state == ST_PLAYING);
    CHECK(g.phase == PH_INPUT);

    game_send(&g, IN_SELECT, 0, 0);
    game_send(&g, IN_SELECT, 0, 1);
    CHECK(g.state == ST_PASS);
    CHECK(game_running(&g) == 1);

    game_send(&g, IN_NEXT_LEVEL, -1, -1);
    CHECK(g.phase == PH_OVER);
    CHECK(game_running(&g) == 0);
}

static void run_game_tests(void)
{
    run_case("G01", "game_init builds an idle board with no initial match",
             test_g01_game_init);
    run_case("G02", "invalid swap restores the board and leaves no history",
             test_g02_invalid_swap_restores_board);
    run_case("G03", "valid swap resolves, logs and advances the turn",
             test_g03_valid_swap_advances_turn);
    run_case("G04", "border-cell swaps stay in range",
             test_g04_boundary_swaps_do_not_overflow);
    run_case("G05", "undo restores the board and score of the previous turn",
             test_g05_undo_restores_previous_turn);
    run_case("G06", "new game resets state and quit stops the controller",
             test_g06_new_game_and_quit);
    run_case("G07", "a valid swap that forms four in a row clears at least four",
             test_g07_valid_swap_forming_four_run);
    run_case("G08", "reaching the target enters PASS and loads the next level",
             test_g08_pass_and_next_level);
    run_case("G09", "using all moves enters FAIL and replay restarts the level",
             test_g09_fail_and_replay_level);
    run_case("G10", "the final level ends the game after next-level input",
             test_g10_final_level_ends_game);
}

int main(void)
{
    printf("GemMatchTests - core module and controller tests\n");
    printf("Undo capacity: %d\n\n", UNDO_DEPTH);

    /* 固定默认随机序列；少数用例会用自己的固定种子覆盖。 */
    srand(20261218);

    run_undo_tests();
    run_log_tests();
    run_board_tests();
    run_queue_tests();
    run_match_tests();
    run_game_tests();

    printf("\n---------- summary ----------\n");
    printf("Cases:  %d run, %d passed, %d failed\n",
           g_cases_run, g_cases_run - g_cases_failed, g_cases_failed);
    printf("Checks: %ld run, %ld failed\n",
           g_checks, g_checks_failed);
    printf("RESULT: %s\n", g_cases_failed == 0 ? "PASS" : "FAIL");

    return g_cases_failed == 0 ? 0 : 1;
}
