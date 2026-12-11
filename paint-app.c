/* paint-app.c - SolariaOS paint program.
 * Pick a colour and a brush size on the left, draw on the canvas with the mouse.
 * The canvas is kept in memory, so closing the window does not erase the picture.
 */
#include "solaria.h"

#define CANVAS_X  38
#define CANVAS_Y  4
#define CANVAS_W  192
#define CANVAS_H  148

static u8  canvas[CANVAS_W * CANVAS_H];
static int color, brush = 1, eraser;
static int stroking, last_x, last_y;

static const int sizes[3] = { 1, 3, 5 };
static const char *size_names[3] = { "1px", "3px", "5px" };

static void paint_init(void)
{
    memset(canvas, C_WHITE, sizeof(canvas));
    color = C_BLACK;
    brush = 1;
    eraser = 0;
    stroking = 0;
}

static void stamp(int cx, int cy)
{
    int s = sizes[brush == 1 ? 0 : brush == 3 ? 1 : 2];
    int half = s / 2;
    u8 c = eraser ? C_WHITE : (u8)color;
    for (int yy = cy - half; yy < cy - half + s; yy++)
        for (int xx = cx - half; xx < cx - half + s; xx++)
            if (xx >= 0 && yy >= 0 && xx < CANVAS_W && yy < CANVAS_H)
                canvas[yy * CANVAS_W + xx] = c;
}

static void line(int x0, int y0, int x1, int y1)      /* Bresenham */
{
    int dx = x1 > x0 ? x1 - x0 : x0 - x1;
    int dy = y1 > y0 ? y1 - y0 : y0 - y1;
    int sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1;
    int err = dx - dy;
    for (;;) {
        stamp(x0, y0);
        if (x0 == x1 && y0 == y1) break;
        int e2 = 2 * err;
        if (e2 > -dy) { err -= dy; x0 += sx; }
        if (e2 < dx)  { err += dx; y0 += sy; }
    }
}

static void paint_draw(int x, int y, int w, int h)
{
    (void)w;
    vga_rect(x, y, CANVAS_X - 2, h, C_PANEL);

    for (int i = 0; i < 16; i++) {                       /* palette */
        int sx = x + 3 + (i & 1) * 16, sy = y + 4 + (i >> 1) * 10;
        vga_rect(sx, sy, 14, 9, (u8)i);
        vga_frame(sx, sy, 14, 9, C_DGRAY);
        if (i == color && !eraser) vga_frame(sx - 1, sy - 1, 16, 11, C_WHITE);
    }
    for (int i = 0; i < 3; i++)
        ui_button(x + 3, y + 90 + i * 12, 30, 11, size_names[i], sizes[i] == brush);
    ui_button(x + 3, y + 126, 30, 11, "Era", eraser);
    ui_button(x + 3, y + 138, 30, 11, "Clr", 0);

    vga_frame(x + CANVAS_X - 1, y + CANVAS_Y - 1, CANVAS_W + 2, CANVAS_H + 2, C_DGRAY);
    vga_blit(x + CANVAS_X, y + CANVAS_Y, CANVAS_W, CANVAS_H, canvas);
}

static void paint_mouse(int rx, int ry, int down, int pressed)
{
    int cx = rx - CANVAS_X, cy = ry - CANVAS_Y;

    if (pressed) {
        for (int i = 0; i < 16; i++) {
            int sx = 3 + (i & 1) * 16, sy = 4 + (i >> 1) * 10;
            if (IN_RECT(rx, ry, sx, sy, 14, 9)) { color = i; eraser = 0; return; }
        }
        for (int i = 0; i < 3; i++)
            if (IN_RECT(rx, ry, 3, 90 + i * 12, 30, 11)) { brush = sizes[i]; return; }
        if (IN_RECT(rx, ry, 3, 126, 30, 11)) { eraser = !eraser; return; }
        if (IN_RECT(rx, ry, 3, 138, 30, 11)) { memset(canvas, C_WHITE, sizeof(canvas)); return; }

        if (IN_RECT(cx, cy, 0, 0, CANVAS_W, CANVAS_H)) {
            stroking = 1;
            last_x = cx; last_y = cy;
            stamp(cx, cy);
        }
        return;
    }

    if (!down) { stroking = 0; return; }
    if (stroking) {
        line(last_x, last_y, cx, cy);
        last_x = cx; last_y = cy;
    }
}

const App paint_app = { "Paint", 236, 168, paint_init, paint_draw, 0, paint_mouse, 0 };
