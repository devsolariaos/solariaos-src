/* game-app.c - Snake for SolariaOS.
 * Steer with the arrow keys / WASD, or click on the board: the snake turns towards the click.
 * Eat the red food, do not hit the walls or yourself. Click / Enter restarts after Game Over.
 */
#include "solaria.h"

#define GW    24
#define GH    16
#define CELL  7
#define GX    1
#define GY    12
#define MAXLEN (GW * GH)

enum { READY, RUNNING, OVER };

static u8  bx[MAXLEN], by[MAXLEN];
static int len, dir, next_dir, state, score, best, food_x, food_y;
static u32 last_ms, seed = 12345;

static const int DX[4] = { 0, 1, 0, -1 };       /* up, right, down, left */
static const int DY[4] = { -1, 0, 1, 0 };

static u32 rnd(void)
{
    seed = seed * 1103515245u + 12345u;
    return (seed >> 16) & 0x7FFF;
}

static void place_food(void)
{
    for (;;) {
        food_x = (int)(rnd() % GW);
        food_y = (int)(rnd() % GH);
        int free_cell = 1;
        for (int i = 0; i < len; i++)
            if (bx[i] == food_x && by[i] == food_y) free_cell = 0;
        if (free_cell) return;
    }
}

static void reset(void)
{
    len = 3;
    for (int i = 0; i < len; i++) { bx[i] = (u8)(8 - i); by[i] = 8; }
    dir = next_dir = 1;
    score = 0;
    state = READY;
    seed += uptime_ms();
    place_food();
}

static void game_init(void) { reset(); }

static void turn(int d)
{
    if (((d + 2) & 3) != dir) next_dir = d;       /* no 180 degree turns */
    if (state == READY) { state = RUNNING; last_ms = uptime_ms(); }
}

static int game_tick(void)
{
    if (state != RUNNING) return 0;
    u32 now = uptime_ms();
    int speed = score * 4 > 70 ? 70 : score * 4;
    if (now - last_ms < (u32)(140 - speed)) return 0;
    last_ms = now;

    dir = next_dir;
    int nx = bx[0] + DX[dir], ny = by[0] + DY[dir];
    if (nx < 0 || ny < 0 || nx >= GW || ny >= GH) { state = OVER; goto over; }
    for (int i = 0; i < len - 1; i++)
        if (bx[i] == nx && by[i] == ny) { state = OVER; goto over; }

    int eat = (nx == food_x && ny == food_y);
    if (eat && len < MAXLEN) len++;
    for (int i = len - 1; i > 0; i--) { bx[i] = bx[i - 1]; by[i] = by[i - 1]; }
    bx[0] = (u8)nx; by[0] = (u8)ny;
    if (eat) { score++; if (score > best) best = score; place_food(); }
    return 1;
over:
    if (score > best) best = score;
    return 1;
}

static void banner(int x, int y, const char *s)
{
    int px = x + GX + (GW * CELL - 8 * k_strlen(s)) / 2;
    vga_text(px + 1, y + 1, s, C_BLACK);
    vga_text(px, y, s, C_YELLOW);
}

static void game_draw(int x, int y, int w, int h)
{
    (void)h;
    vga_rect(x, y, w, GY, C_PANEL);
    char a[12], b[12], line[40];
    k_itoa(score, a);
    k_itoa(best, b);
    int p = 0;
    const char *t1 = "Score ", *t2 = "  Best ";
    while (*t1) line[p++] = *t1++;
    for (int i = 0; a[i]; i++) line[p++] = a[i];
    while (*t2) line[p++] = *t2++;
    for (int i = 0; b[i]; i++) line[p++] = b[i];
    line[p] = 0;
    vga_text(x + 4, y + 2, line, C_TEXT);

    vga_rect(x + GX, y + GY, GW * CELL, GH * CELL, C_BLACK);
    vga_rect(x + GX + food_x * CELL + 1, y + GY + food_y * CELL + 1, CELL - 2, CELL - 2, C_LRED);
    for (int i = len - 1; i >= 0; i--)
        vga_rect(x + GX + bx[i] * CELL, y + GY + by[i] * CELL, CELL - 1, CELL - 1,
                 i == 0 ? C_LGREEN : C_GREEN);

    if (state == READY) banner(x, y + GY + 44, "Click or press an arrow");
    if (state == OVER)  { banner(x, y + GY + 38, "GAME OVER"); banner(x, y + GY + 52, "Click to restart"); }
}

static void game_key(int k)
{
    if (k == KEY_UP || k == 'w') turn(0);
    else if (k == KEY_RIGHT || k == 'd') turn(1);
    else if (k == KEY_DOWN || k == 's') turn(2);
    else if (k == KEY_LEFT || k == 'a') turn(3);
    else if ((k == '\n' || k == 'r') && state == OVER) reset();
}

static void game_mouse(int rx, int ry, int down, int pressed)
{
    (void)down;
    if (!pressed) return;
    if (state == OVER) { reset(); return; }
    int cx = (rx - GX) / CELL, cy = (ry - GY) / CELL;
    int dx = cx - bx[0], dy = cy - by[0];
    if (state == READY && dx == 0 && dy == 0) { turn(dir); return; }
    int adx = dx < 0 ? -dx : dx, ady = dy < 0 ? -dy : dy;
    if (adx > ady) turn(dx > 0 ? 1 : 3);
    else if (ady > 0) turn(dy > 0 ? 2 : 0);
}

const App game_app = { "Snake", 172, 138, game_init, game_draw, game_key, game_mouse, game_tick };
