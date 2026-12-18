#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <windowsx.h>
#include <wchar.h>

#include "view.h"

/*
 * view.c —— 宝石消消乐的图形界面与鼠标输入
 *
 * 本文件只负责“把状态画出来”和“把玩家操作翻译成 Input”。
 * 选中的格子、交换是否合法、分数和游戏是否结束都由 Game 管理。
 */

enum {
    WINDOW_WIDTH  = 640,
    WINDOW_HEIGHT = 656,
    BOARD_X = 96,
    BOARD_Y = 118,
    CELL_SIZE = 56,
    TILE_INSET = 3,
    TILE_RADIUS = 16
};

typedef enum {
    BTN_NONE = -1,
    BTN_UNDO = 0,
    BTN_NEW,
    BTN_QUIT,
    BTN_COUNT
} ButtonId;

static const wchar_t WINDOW_CLASS_NAME[] = L"GemMatchViewWindow";

static HINSTANCE g_instance = NULL;
static HWND g_hwnd = NULL;
static HBRUSH g_class_brush = NULL;
static HCURSOR g_hand_cursor = NULL;

/* 鼠标位置和“是否在窗口内”只用于画悬停效果，不参与游戏规则判断。 */
static int g_mouse_x = 0;
static int g_mouse_y = 0;
static int g_mouse_inside = 0;
static ButtonId g_pressed_button = BTN_NONE;

static HFONT g_font_title = NULL;
static HFONT g_font_score = NULL;
static HFONT g_font_button = NULL;
static HFONT g_font_gem = NULL;

static HDC g_mem_dc = NULL;
static HBITMAP g_mem_bmp = NULL;
static HBITMAP g_mem_old_bmp = NULL;
static int g_mem_width = 0;
static int g_mem_height = 0;

/* view_draw 保存最近一帧所需的数据；真正的绘制发生在 WM_PAINT 中。 */
static Board g_board;
static int g_score = 0;
static Pos g_first = {-1, -1};
static int g_has_first = 0;
static int g_has_board = 0;

/* 消息处理函数先把事件放在这里，view_poll 再把它交给调用者。 */
static Input g_pending_input;
static int g_has_pending_input = 0;

static const COLORREF COLOR_BG = RGB(22, 26, 43);
static const COLORREF COLOR_BOARD_BACK = RGB(13, 17, 31);
static const COLORREF COLOR_BOARD_EDGE = RGB(57, 69, 106);
static const COLORREF COLOR_CELL = RGB(32, 38, 59);
static const COLORREF COLOR_CELL_EDGE = RGB(49, 57, 86);
static const COLORREF COLOR_TEXT = RGB(240, 244, 255);
static const COLORREF COLOR_MUTED = RGB(255, 210, 102);
static const COLORREF COLOR_BUTTON = RGB(43, 51, 79);
static const COLORREF COLOR_BUTTON_EDGE = RGB(97, 111, 154);
static const COLORREF COLOR_SELECT = RGB(255, 220, 96);

static const COLORREF GEM_COLOR[GEMS] = {
    RGB(232, 74, 95),    /* 0：红 */
    RGB(35, 169, 120),   /* 1：绿 */
    RGB(245, 197, 66),   /* 2：黄 */
    RGB(61, 126, 255),   /* 3：蓝 */
    RGB(148, 87, 214)    /* 4：紫 */
};

static const COLORREF GEM_EDGE[GEMS] = {
    RGB(255, 137, 153),
    RGB(107, 224, 177),
    RGB(255, 226, 140),
    RGB(127, 174, 255),
    RGB(197, 144, 247)
};

static const wchar_t GEM_LABEL[GEMS] = {L'R', L'G', L'Y', L'B', L'P'};

/* 三个按钮的位置（客户区坐标，单位：像素）。 */
static const RECT BUTTON_UNDO = {BOARD_X, 584, BOARD_X + 140, 628};
static const RECT BUTTON_NEW = {BOARD_X + 154, 584, BOARD_X + 294, 628};
static const RECT BUTTON_QUIT = {BOARD_X + 308, 584, BOARD_X + 448, 628};

static HFONT make_font(int pixel_height, int weight, const wchar_t *face)
{
    return CreateFontW(
        -pixel_height, 0, 0, 0, weight, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, face
    );
}

static void release_fonts(void)
{
    if (g_font_title)  { DeleteObject(g_font_title);  g_font_title = NULL; }
    if (g_font_score)  { DeleteObject(g_font_score);  g_font_score = NULL; }
    if (g_font_button) { DeleteObject(g_font_button); g_font_button = NULL; }
    if (g_font_gem)    { DeleteObject(g_font_gem);    g_font_gem = NULL; }
}

static void release_backbuffer(void)
{
    if (g_mem_dc) {
        if (g_mem_old_bmp) SelectObject(g_mem_dc, g_mem_old_bmp);
        DeleteDC(g_mem_dc);
        g_mem_dc = NULL;
    }
    if (g_mem_bmp) {
        DeleteObject(g_mem_bmp);
        g_mem_bmp = NULL;
    }
    g_mem_old_bmp = NULL;
    g_mem_width = 0;
    g_mem_height = 0;
}

static void queue_input(InputType type, int r, int c)
{
    if (g_has_pending_input) return;
    g_pending_input.type = type;
    g_pending_input.a.r = r;
    g_pending_input.a.c = c;
    g_has_pending_input = 1;
}

/* 把客户区坐标换成棋盘行列；落在棋盘外返回 0。 */
static int board_cell_at(int x, int y, int *r, int *c)
{
    if (x < BOARD_X || x >= BOARD_X + COLS * CELL_SIZE ||
        y < BOARD_Y || y >= BOARD_Y + ROWS * CELL_SIZE) {
        return 0;
    }
    *c = (x - BOARD_X) / CELL_SIZE;
    *r = (y - BOARD_Y) / CELL_SIZE;
    return 1;
}

static ButtonId hit_button_at(int x, int y)
{
    POINT p = {x, y};
    if (PtInRect(&BUTTON_UNDO, p)) return BTN_UNDO;
    if (PtInRect(&BUTTON_NEW, p)) return BTN_NEW;
    if (PtInRect(&BUTTON_QUIT, p)) return BTN_QUIT;
    return BTN_NONE;
}

/* 0..255 的三角波，纯整数计算，用来做选中框的呼吸亮度。 */
static int pulse_wave(void)
{
    const DWORD period = 1600;
    const DWORD half = period / 2;
    DWORD phase = GetTickCount() % period;
    if (phase < half) {
        return (int)(phase * 255 / half);
    }
    return (int)((period - phase) * 255 / half);
}

/* 在矩形内画一个圆角矩形；fill 是填充色，border 是边框色。 */
static void fill_round_rect(HDC dc, int left, int top, int right, int bottom,
                            int radius, COLORREF fill, COLORREF border,
                            int border_width)
{
    HBRUSH brush = CreateSolidBrush(fill);
    HPEN pen = CreatePen(PS_SOLID, border_width > 0 ? border_width : 1,
                         border_width > 0 ? border : fill);
    HGDIOBJ old_brush = SelectObject(dc, brush);
    HGDIOBJ old_pen = SelectObject(dc, border_width > 0
                                      ? (HGDIOBJ)pen
                                      : GetStockObject(NULL_PEN));

    RoundRect(dc, left, top, right, bottom, radius * 2, radius * 2);

    SelectObject(dc, old_pen);
    SelectObject(dc, old_brush);
    DeleteObject(pen);
    DeleteObject(brush);
}

static void draw_button(HDC dc, const RECT *rect, const wchar_t *label,
                        int hovered, int pressed)
{
    COLORREF fill = COLOR_BUTTON;
    COLORREF edge = COLOR_BUTTON_EDGE;
    COLORREF text = COLOR_TEXT;
    int border_width = 1;

    if (pressed) {
        fill = RGB(31, 40, 67);              /* 按下去：更深 */
        edge = RGB(232, 184, 75);
        text = RGB(255, 237, 180);
        border_width = 2;
    } else if (hovered) {
        fill = RGB(58, 73, 114);             /* 悬停：更亮 */
        edge = COLOR_SELECT;
        border_width = 2;
    }

    fill_round_rect(dc, rect->left, rect->top, rect->right, rect->bottom,
                    12, fill, edge, border_width);

    HGDIOBJ old_font = SelectObject(dc, g_font_button);
    SetTextColor(dc, text);
    RECT text_rect = *rect;
    if (pressed) {
        /* 文字下沉 1 像素，手上有“按下去了”的感觉。 */
        text_rect.top += 1;
        text_rect.bottom += 1;
    }
    DrawTextW(dc, label, -1, &text_rect,
              DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    SelectObject(dc, old_font);
}

static void draw_tile(HDC dc, int r, int c, int value,
                      int selected, int hovered)
{
    int left = BOARD_X + c * CELL_SIZE + TILE_INSET;
    int top = BOARD_Y + r * CELL_SIZE + TILE_INSET;
    int right = BOARD_X + (c + 1) * CELL_SIZE - TILE_INSET;
    int bottom = BOARD_Y + (r + 1) * CELL_SIZE - TILE_INSET;
    int pulse = selected ? pulse_wave() : 0;

    if (selected) {
        /*
         * 先画一圈比宝石大 3 像素的金色光晕，再让宝石盖住中间。
         * 颜色由 pulse_wave() 驱动，所以选中框会缓慢明暗呼吸。
         */
        COLORREF halo = RGB(45 + pulse * 85 / 255,
                            38 + pulse * 60 / 255,
                            18 + pulse * 30 / 255);
        fill_round_rect(dc, left - 3, top - 3, right + 3, bottom + 3,
                        TILE_RADIUS + 3, halo, halo, 0);
    }

    if (value >= 0 && value < GEMS) {
        fill_round_rect(dc, left, top, right, bottom,
                        TILE_RADIUS, GEM_COLOR[value],
                        GEM_EDGE[value], 1);

        /* 左上角一小条亮色，让平面色块有一点宝石的高光。 */
        int shine_left = left + 8;
        int shine_top = top + 6;
        fill_round_rect(dc, shine_left, shine_top,
                        right - 14, shine_top + 5, 4,
                        GEM_EDGE[value], GEM_EDGE[value], 0);

        HGDIOBJ old_font = SelectObject(dc, g_font_gem);
        SetTextColor(dc, value == 2 ? RGB(70, 49, 8) : RGB(255, 255, 255));
        RECT text_rect = {left, top, right, bottom};
        DrawTextW(dc, &GEM_LABEL[value], 1, &text_rect,
                  DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        SelectObject(dc, old_font);
    } else {
        /* EMPTY：画一个安静的暗格，不绘制文字。 */
        fill_round_rect(dc, left, top, right, bottom,
                        TILE_RADIUS, COLOR_CELL, COLOR_CELL_EDGE, 1);
    }

    if (selected) {
        /* 用会呼吸的亮金色边框标出第一格，不遮住宝石文字。 */
        COLORREF bright = RGB(185 + pulse * 70 / 255,
                              150 + pulse * 70 / 255,
                              45 + pulse * 51 / 255);
        HPEN pen = CreatePen(PS_SOLID, 3, bright);
        HGDIOBJ old_pen = SelectObject(dc, pen);
        HGDIOBJ old_brush = SelectObject(dc, GetStockObject(NULL_BRUSH));
        RoundRect(dc, left, top, right, bottom,
                  TILE_RADIUS * 2, TILE_RADIUS * 2);
        SelectObject(dc, old_brush);
        SelectObject(dc, old_pen);
        DeleteObject(pen);
    } else if (hovered) {
        /* 鼠标悬停但还没选中：淡蓝白色细描边，和金色选中态区分开。 */
        HPEN pen = CreatePen(PS_SOLID, 2, RGB(188, 201, 233));
        HGDIOBJ old_pen = SelectObject(dc, pen);
        HGDIOBJ old_brush = SelectObject(dc, GetStockObject(NULL_BRUSH));
        RoundRect(dc, left - 2, top - 2, right + 2, bottom + 2,
                  (TILE_RADIUS + 2) * 2, (TILE_RADIUS + 2) * 2);
        SelectObject(dc, old_brush);
        SelectObject(dc, old_pen);
        DeleteObject(pen);
    }
}

static void draw_scene(HDC dc, int width, int height)
{
    RECT full = {0, 0, width, height};
    FillRect(dc, &full, g_class_brush);
    SetBkMode(dc, TRANSPARENT);

    /* 标题 */
    HGDIOBJ old_font = SelectObject(dc, g_font_title);
    SetTextColor(dc, COLOR_TEXT);
    RECT title_rect = {BOARD_X, 24, 365, 72};
    DrawTextW(dc, L"宝石消消乐", -1, &title_rect,
              DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    /* 分数 */
    SelectObject(dc, g_font_score);
    SetTextColor(dc, COLOR_MUTED);
    wchar_t score_text[48];
    swprintf(score_text, sizeof(score_text) / sizeof(score_text[0]),
             L"得分  %d", g_score);
    RECT score_rect = {365, 30, BOARD_X + 448, 70};
    DrawTextW(dc, score_text, -1, &score_rect,
              DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
    SelectObject(dc, old_font);

    /* 棋盘外框和底板 */
    fill_round_rect(dc, BOARD_X - 10, BOARD_Y - 10,
                    BOARD_X + COLS * CELL_SIZE + 10,
                    BOARD_Y + ROWS * CELL_SIZE + 10,
                    22, COLOR_BOARD_BACK, COLOR_BOARD_EDGE, 1);

    int hover_r = -1;
    int hover_c = -1;
    if (g_mouse_inside &&
        !board_cell_at(g_mouse_x, g_mouse_y, &hover_r, &hover_c)) {
        hover_r = -1;
        hover_c = -1;
    }

    if (g_has_board) {
        for (int r = 0; r < ROWS; ++r) {
            for (int c = 0; c < COLS; ++c) {
                int selected = g_has_first
                               && g_first.r == r && g_first.c == c;
                int hovered = r == hover_r && c == hover_c;
                draw_tile(dc, r, c, g_board.cell[r][c],
                          selected, hovered);
            }
        }
    } else {
        /* 第一帧数据还没到时，先画空格子占位。 */
        for (int r = 0; r < ROWS; ++r) {
            for (int c = 0; c < COLS; ++c) {
                draw_tile(dc, r, c, EMPTY, 0, 0);
            }
        }
    }

    ButtonId hover_button = g_mouse_inside
                            ? hit_button_at(g_mouse_x, g_mouse_y)
                            : BTN_NONE;
    draw_button(dc, &BUTTON_UNDO, L"撤销  U",
                hover_button == BTN_UNDO, g_pressed_button == BTN_UNDO);
    draw_button(dc, &BUTTON_NEW, L"新游戏  R",
                hover_button == BTN_NEW, g_pressed_button == BTN_NEW);
    draw_button(dc, &BUTTON_QUIT, L"退出  Esc",
                hover_button == BTN_QUIT, g_pressed_button == BTN_QUIT);
}

static void paint_window(HWND hwnd)
{
    PAINTSTRUCT ps;
    HDC target = BeginPaint(hwnd, &ps);
    if (!target) return;

    RECT client;
    GetClientRect(hwnd, &client);
    int width = client.right - client.left;
    int height = client.bottom - client.top;

    if (width <= 0 || height <= 0) {
        EndPaint(hwnd, &ps);
        return;
    }

    if (!g_mem_dc || !g_mem_bmp ||
        g_mem_width != width || g_mem_height != height) {
        release_backbuffer();
        g_mem_dc = CreateCompatibleDC(target);
        g_mem_bmp = CreateCompatibleBitmap(target, width, height);
        if (g_mem_dc && g_mem_bmp) {
            g_mem_old_bmp = SelectObject(g_mem_dc, g_mem_bmp);
            g_mem_width = width;
            g_mem_height = height;
        } else {
            release_backbuffer();
        }
    }

    if (g_mem_dc && g_mem_bmp) {
        draw_scene(g_mem_dc, width, height);
        BitBlt(target, 0, 0, width, height, g_mem_dc, 0, 0, SRCCOPY);
    } else {
        /* 内存不足时仍可直接绘制，避免留下空白窗口。 */
        draw_scene(target, width, height);
    }

    EndPaint(hwnd, &ps);
}

static LRESULT CALLBACK window_proc(HWND hwnd, UINT message,
                                    WPARAM wparam, LPARAM lparam)
{
    switch (message) {
    case WM_ERASEBKGND:
        return 1;  /* WM_PAINT 会铺满整个客户区，不需要系统先擦一次。 */

    case WM_PAINT:
        paint_window(hwnd);
        return 0;

    case WM_MOUSEMOVE: {
        int was_inside = g_mouse_inside;
        int old_x = g_mouse_x;
        int old_y = g_mouse_y;
        g_mouse_x = GET_X_LPARAM(lparam);
        g_mouse_y = GET_Y_LPARAM(lparam);
        g_mouse_inside = 1;

        /* 让系统在鼠标离开客户区时补发一次 WM_MOUSELEAVE。 */
        TRACKMOUSEEVENT track;
        track.cbSize = sizeof(track);
        track.dwFlags = TME_LEAVE;
        track.hwndTrack = hwnd;
        track.dwHoverTime = 0;
        TrackMouseEvent(&track);

        /* 悬停状态变化时立即安排重绘；不产生任何游戏事件。 */
        if (!was_inside || g_mouse_x != old_x || g_mouse_y != old_y) {
            InvalidateRect(hwnd, NULL, FALSE);
        }
        return 0;
    }

    case WM_MOUSELEAVE:
        g_mouse_inside = 0;
        InvalidateRect(hwnd, NULL, FALSE);
        return 0;

    case WM_SETCURSOR:
        if (LOWORD(lparam) == HTCLIENT) {
            POINT p;
            int r, c;
            if (GetCursorPos(&p) && ScreenToClient(hwnd, &p) &&
                (hit_button_at(p.x, p.y) != BTN_NONE ||
                 board_cell_at(p.x, p.y, &r, &c))) {
                if (g_hand_cursor) {
                    SetCursor(g_hand_cursor);
                    return TRUE;
                }
            }
        }
        return DefWindowProcW(hwnd, message, wparam, lparam);

    case WM_LBUTTONDOWN: {
        POINT p;
        int r, c;
        p.x = GET_X_LPARAM(lparam);
        p.y = GET_Y_LPARAM(lparam);
        g_mouse_x = p.x;
        g_mouse_y = p.y;
        g_mouse_inside = 1;
        g_pressed_button = hit_button_at(p.x, p.y);

        if (g_pressed_button == BTN_UNDO) {
            queue_input(IN_UNDO, -1, -1);
        } else if (g_pressed_button == BTN_NEW) {
            queue_input(IN_NEW, -1, -1);
        } else if (g_pressed_button == BTN_QUIT) {
            queue_input(IN_QUIT, -1, -1);
        } else if (board_cell_at(p.x, p.y, &r, &c)) {
            queue_input(IN_SELECT, r, c);
        }
        InvalidateRect(hwnd, NULL, FALSE);
        return 0;
    }

    case WM_LBUTTONUP:
        g_pressed_button = BTN_NONE;
        g_mouse_x = GET_X_LPARAM(lparam);
        g_mouse_y = GET_Y_LPARAM(lparam);
        g_mouse_inside = 1;
        InvalidateRect(hwnd, NULL, FALSE);
        return 0;

    case WM_KEYDOWN:
        /* 按住按键时的自动重复不再当作新事件。 */
        if (lparam & 0x40000000) return 0;

        if (wparam == VK_ESCAPE || wparam == 'Q') {
            queue_input(IN_QUIT, -1, -1);
        } else if (wparam == 'U' ||
                   (wparam == 'Z' && (GetKeyState(VK_CONTROL) & 0x8000))) {
            queue_input(IN_UNDO, -1, -1);
        } else if (wparam == 'R' || wparam == 'N') {
            queue_input(IN_NEW, -1, -1);
        }
        return 0;

    case WM_CLOSE:
        /* 不在这里销毁窗口：先让 controller 收到 IN_QUIT 并结束回合。 */
        queue_input(IN_QUIT, -1, -1);
        return 0;

    case WM_DESTROY:
        g_hwnd = NULL;
        return 0;

    default:
        return DefWindowProcW(hwnd, message, wparam, lparam);
    }
}

int view_init(void)
{
    if (g_hwnd) return 1;

    g_instance = GetModuleHandleW(NULL);
    if (!g_instance) return 0;

    g_class_brush = CreateSolidBrush(COLOR_BG);
    if (!g_class_brush) return 0;

    g_font_title = make_font(32, FW_BOLD, L"Microsoft YaHei UI");
    g_font_score = make_font(26, FW_BOLD, L"Microsoft YaHei UI");
    g_font_button = make_font(19, FW_NORMAL, L"Microsoft YaHei UI");
    g_font_gem = make_font(27, FW_BOLD, L"Segoe UI");
    g_hand_cursor = LoadCursorW(NULL, MAKEINTRESOURCEW(32649)); /* IDC_HAND */

    if (!g_font_title || !g_font_score || !g_font_button || !g_font_gem) {
        release_fonts();
        DeleteObject(g_class_brush);
        g_class_brush = NULL;
        return 0;
    }

    WNDCLASSEXW wc;
    ZeroMemory(&wc, sizeof(wc));
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = window_proc;
    wc.hInstance = g_instance;
    wc.hCursor = LoadCursorW(NULL, MAKEINTRESOURCEW(32512));
    wc.hbrBackground = g_class_brush;
    wc.lpszClassName = WINDOW_CLASS_NAME;

    if (!RegisterClassExW(&wc)) {
        release_fonts();
        DeleteObject(g_class_brush);
        g_class_brush = NULL;
        return 0;
    }

    RECT window_rect = {0, 0, WINDOW_WIDTH, WINDOW_HEIGHT};
    DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    AdjustWindowRectEx(&window_rect, style, FALSE, 0);
    int window_width = window_rect.right - window_rect.left;
    int window_height = window_rect.bottom - window_rect.top;
    int screen_width = GetSystemMetrics(SM_CXSCREEN);
    int screen_height = GetSystemMetrics(SM_CYSCREEN);
    int x = (screen_width - window_width) / 2;
    int y = (screen_height - window_height) / 2;
    if (x < 0) x = 0;
    if (y < 0) y = 0;

    g_has_pending_input = 0;
    g_mouse_x = 0;
    g_mouse_y = 0;
    g_mouse_inside = 0;
    g_pressed_button = BTN_NONE;
    g_hwnd = CreateWindowExW(0, WINDOW_CLASS_NAME, L"宝石消消乐",
                             style, x, y, window_width, window_height,
                             NULL, NULL, g_instance, NULL);
    if (!g_hwnd) {
        UnregisterClassW(WINDOW_CLASS_NAME, g_instance);
        release_fonts();
        DeleteObject(g_class_brush);
        g_class_brush = NULL;
        return 0;
    }

    ShowWindow(g_hwnd, SW_SHOW);
    UpdateWindow(g_hwnd);
    return 1;
}

void view_close(void)
{
    release_backbuffer();

    HWND hwnd = g_hwnd;
    g_hwnd = NULL;
    if (hwnd) DestroyWindow(hwnd);

    if (g_instance) {
        UnregisterClassW(WINDOW_CLASS_NAME, g_instance);
        g_instance = NULL;
    }
    release_fonts();
    if (g_class_brush) {
        DeleteObject(g_class_brush);
        g_class_brush = NULL;
    }
    g_has_pending_input = 0;
    g_has_board = 0;
    g_mouse_inside = 0;
    g_pressed_button = BTN_NONE;
    g_hand_cursor = NULL;
}

void view_draw(const Board *b, int score, Pos first, int has_first)
{
    if (b) {
        g_board = *b;
        g_has_board = 1;
    } else {
        g_has_board = 0;
    }

    g_score = score;
    g_first = first;
    g_has_first = has_first ? 1 : 0;

    if (g_hwnd) {
        InvalidateRect(g_hwnd, NULL, FALSE);
        UpdateWindow(g_hwnd);
    }
}

int view_poll(Input *in)
{
    if (!in) return 0;

    in->type = IN_NONE;
    in->a.r = -1;
    in->a.c = -1;

    if (g_has_pending_input) {
        *in = g_pending_input;
        g_has_pending_input = 0;
        return 1;
    }
    if (!g_hwnd) return 0;

    MSG msg;
    while (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE)) {
        if (msg.message == WM_QUIT) {
            in->type = IN_QUIT;
            return 1;
        }

        TranslateMessage(&msg);
        DispatchMessageW(&msg);

        if (g_has_pending_input) {
            *in = g_pending_input;
            g_has_pending_input = 0;
            return 1;
        }
    }
    return 0;
}

void view_wait(int ms)
{
    if (ms > 0) Sleep((DWORD)ms);
}
