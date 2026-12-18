#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include "game.h"
#include "view.h"

int main(void)
{
    Game g;
    Input in;

    /* 给 board_init 的随机数用 */
    srand((unsigned)time(NULL));

    game_init(&g);

    /* view_init 返回非 0 表示成功 */
    if (!view_init()) {
        fprintf(stderr, "view_init failed\n");
        return 1;
    }

    while (game_running(&g)) {
        /* 画一帧：棋盘、分数、已选中格、关卡信息 */
        view_draw_level(&g.board, g.score, g.first, g.has_first,
                        g.level, LEVEL_COUNT, g.target, g.moves_left,
                        (int)g.state);

        /* 取一次输入：返回 1 表示取到事件 */
        if (view_poll(&in)) {
            game_handle(&g, &in);
        }

        /* 节流，约 60 帧/秒，避免空转把 CPU 打满 */
        view_wait(16);
    }

    view_close();
    return 0;
}