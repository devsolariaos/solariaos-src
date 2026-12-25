/* settings-app.c - SolariaOS settings. Currently: desktop wallpaper.
 * Click a preview to apply it. The sunset gradient is the default.
 */
#include "solaria.h"

#define TH_W  80
#define TH_H  46
#define TH_Y  18
static const int th_x[2] = { 8, 106 };
static const char *names[2] = { "Sunset", "Neon" };

static void thumb(int x, int y, int which)
{
    for (int ty = 0; ty < TH_H; ty++)
        for (int tx = 0; tx < TH_W; tx++) {
            u8 c = which == 0 ? (u8)(C_DESK0 + ty * C_DESK_COUNT / TH_H)
                              : wallpaper_pixels[(ty * 4) * WALL_W + tx * 4];
            vga_pixel(x + tx, y + ty, c);
        }
}

static void settings_draw(int x, int y, int w, int h)
{
    (void)w; (void)h;
    vga_text(x + 6, y + 4, "Desktop wallpaper", C_TEXT);
    int sel = wallpaper_get();
    for (int i = 0; i < 2; i++) {
        int tx = x + th_x[i], ty = y + TH_Y;
        if (i == sel) {
            vga_frame(tx - 3, ty - 3, TH_W + 6, TH_H + 6, C_ACCENT);
            vga_frame(tx - 2, ty - 2, TH_W + 4, TH_H + 4, C_ACCENT);
        } else {
            vga_frame(tx - 1, ty - 1, TH_W + 2, TH_H + 2, C_DGRAY);
        }
        thumb(tx, ty, i);
        vga_text(tx + (TH_W - 8 * k_strlen(names[i])) / 2, ty + TH_H + 7, names[i], C_TEXT);
    }
    vga_text(x + 6, y + 88, "Click one to apply", C_DGRAY);
}

static void settings_mouse(int rx, int ry, int down, int pressed)
{
    (void)down;
    if (!pressed) return;
    for (int i = 0; i < 2; i++)
        if (IN_RECT(rx, ry, th_x[i], TH_Y, TH_W, TH_H)) wallpaper_set(i);
}

const App settings_app = { "Settings", 196, 118, 0, settings_draw, 0, settings_mouse, 0 };
