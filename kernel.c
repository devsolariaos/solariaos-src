/* kernel.c - SolariaOS kernel
 *   - freestanding helpers (memset, strlen, ...)
 *   - RAM file system
 *   - desktop, window manager, taskbar and start menu
 * Entered in 32-bit protected mode from boot.asm, VGA mode 13h already set.
 */
#include "solaria.h"

extern char _bss_start[], _bss_end[];

/* ===================================================================== */
/*  Freestanding helpers                                                  */
/* ===================================================================== */
void *memset(void *d, int c, unsigned long n)
{
    unsigned char *p = (unsigned char *)d;
    while (n--) *p++ = (unsigned char)c;
    return d;
}

void *memcpy(void *d, const void *s, unsigned long n)
{
    unsigned char *dp = (unsigned char *)d;
    const unsigned char *sp = (const unsigned char *)s;
    while (n--) *dp++ = *sp++;
    return d;
}

void *memmove(void *d, const void *s, unsigned long n)
{
    unsigned char *dp = (unsigned char *)d;
    const unsigned char *sp = (const unsigned char *)s;
    if (dp < sp) {
        while (n--) *dp++ = *sp++;
    } else {
        dp += n; sp += n;
        while (n--) *--dp = *--sp;
    }
    return d;
}

int k_strlen(const char *s)
{
    int n = 0;
    while (s[n]) n++;
    return n;
}

int k_strcmp(const char *a, const char *b)
{
    while (*a && *a == *b) { a++; b++; }
    return (unsigned char)*a - (unsigned char)*b;
}

void k_strncpy(char *dst, const char *src, int n)
{
    int i = 0;
    while (i < n - 1 && src[i]) { dst[i] = src[i]; i++; }
    dst[i] = 0;
}

void k_itoa(int v, char *out)
{
    char tmp[12];
    int n = 0, neg = 0;
    if (v < 0) { neg = 1; v = -v; }
    do { tmp[n++] = (char)('0' + v % 10); v /= 10; } while (v);
    if (neg) tmp[n++] = '-';
    while (n) *out++ = tmp[--n];
    *out = 0;
}

/* ===================================================================== */
/*  RAM file system (contents are lost when the machine is turned off)    */
/* ===================================================================== */
RamFile ramfs[FS_MAX_FILES];

int fs_find(const char *name)
{
    for (int i = 0; i < FS_MAX_FILES; i++)
        if (ramfs[i].used && k_strcmp(ramfs[i].name, name) == 0) return i;
    return -1;
}

int fs_write(const char *name, const char *data, int size)
{
    int i = fs_find(name);
    if (i < 0) {
        for (i = 0; i < FS_MAX_FILES; i++)
            if (!ramfs[i].used) break;
        if (i == FS_MAX_FILES) return -1;
    }
    if (size > FS_DATA_MAX) size = FS_DATA_MAX;
    ramfs[i].used = 1;
    k_strncpy(ramfs[i].name, name, FS_NAME_LEN);
    memcpy(ramfs[i].data, data, (unsigned long)size);
    ramfs[i].size = size;
    return i;
}

void fs_delete(int slot)
{
    if (slot >= 0 && slot < FS_MAX_FILES) ramfs[slot].used = 0;
}

int fs_count(void)
{
    int n = 0;
    for (int i = 0; i < FS_MAX_FILES; i++) if (ramfs[i].used) n++;
    return n;
}

int fs_nth(int n)
{
    for (int i = 0; i < FS_MAX_FILES; i++)
        if (ramfs[i].used && n-- == 0) return i;
    return -1;
}

static void fs_add(const char *name, const char *text)
{
    fs_write(name, text, k_strlen(text));
}

static void fs_init(void)
{
    fs_add("README.TXT",
           "Welcome to SolariaOS!\n\n"
           "A tiny GUI operating system.\n\n"
           "F1 Notes F2 Files F3 Paint\n"
           "F4 About F5 Term F6 Calc\n"
           "F7 Snake  Esc = close\n\n"
           "Files live in RAM and are\n"
           "lost when you shut down.");
    fs_add("TODO.TXT",
           "Ideas:\n"
           "- Type here, press Save\n"
           "- Open files from Files\n"
           "- Draw something in Paint");
}

/* ===================================================================== */
/*  About window                                                          */
/* ===================================================================== */
static void about_draw(int x, int y, int w, int h)
{
    (void)w; (void)h;
    vga_disc(x + 28, y + 38, 22, C_ACCENT);
    vga_disc(x + 28, y + 38, 16, C_YELLOW);
    vga_text(x + 62, y + 10, "SolariaOS", C_TEXT);
    vga_text(x + 63, y + 10, "SolariaOS", C_TEXT);
    vga_text(x + 62, y + 24, "Version 1.0", C_TEXT);
    vga_text(x + 62, y + 36, "Tiny GUI OS", C_TEXT);
    vga_text(x + 62, y + 48, "VGA 320x200", C_TEXT);
    vga_text(x + 62, y + 60, "Kernel in C/C++", C_TEXT);
}

static const App about_app = { "About", 196, 92, 0, about_draw, 0, 0, 0 };

/* ===================================================================== */
/*  Window manager                                                        */
/* ===================================================================== */
typedef struct { int open, x, y; } Win;

static const App *apps[APP_COUNT] = {
    &notes_app, &files_app, &paint_app, &terminal_app, &calc_app, &game_app,
    &settings_app, &about_app
};
static int wallpaper;                     /* 0 = sunset gradient, 1 = neon image */
int  wallpaper_get(void) { return wallpaper; }
static Win win[APP_COUNT];
static int zord[APP_COUNT], zn;           /* z-order, last = topmost */
static int menu_open, drag = -1, drag_ox, drag_oy, capture = -1;
static int prev_down;
static int dirty = 1;
static char clock_str[6] = "--:--";

static void z_remove(int a)
{
    int j = 0;
    for (int i = 0; i < zn; i++) if (zord[i] != a) zord[j++] = zord[i];
    zn = j;
}

void wm_open(int a)
{
    win[a].open = 1;
    z_remove(a);
    zord[zn++] = a;
    dirty = 1;
}

void wallpaper_set(int n)
{
    wallpaper = n ? 1 : 0;
    dirty = 1;
}

static void wm_close(int a)
{
    win[a].open = 0;
    z_remove(a);
    if (drag == a) drag = -1;
    if (capture == a) capture = -1;
    dirty = 1;
}

/* ---------------- menu ---------------- */
#define MENU_X       2
#define MENU_W       136
#define MENU_ITEM_H  12
#define MENU_COUNT   10
static const char *menu_items[MENU_COUNT] = {
    "Notes", "Files", "Paint", "Terminal", "Calculator", "Snake", "Settings",
    "About SolariaOS", "Restart", "Shut Down"
};
#define MENU_H  (MENU_COUNT * MENU_ITEM_H + 4)
#define MENU_Y  (SCREEN_H - TASKBAR_H - MENU_H)

static int menu_hit(int mx, int my)
{
    if (!IN_RECT(mx, my, MENU_X, MENU_Y + 2, MENU_W, MENU_COUNT * MENU_ITEM_H)) return -1;
    return (my - MENU_Y - 2) / MENU_ITEM_H;
}

static void shutdown_screen(void)
{
    vga_reset_clip();
    vga_clear(C_BLACK);
    vga_disc(SCREEN_W / 2, 70, 20, C_ACCENT);
    vga_disc(SCREEN_W / 2, 70, 14, C_YELLOW);
    vga_text_scaled(52, 106, "SolariaOS", C_WHITE, 3);
    vga_text(56, 140, "It is now safe to turn off", C_LGRAY);
    vga_text(80, 152, "your device.", C_LGRAY);
    vga_flip();
    system_shutdown();
}

static void run_menu_item(int i)
{
    if (i < APP_COUNT) wm_open(i);            /* menu order == app order */
    else if (i == APP_COUNT) system_reboot();
    else shutdown_screen();
}

/* ---------------- taskbar ---------------- */
#define START_X  2
#define START_W  70
#define TB_Y     (SCREEN_H - TASKBAR_H + 2)
#define TB_BTN_W 48

static int tb_w(void)                      /* buttons shrink when many windows are open */
{
    int n = 0;
    for (int i = 0; i < APP_COUNT; i++) if (win[i].open) n++;
    if (n == 0) return TB_BTN_W;
    int w = (196 + 2) / n - 2;
    return w > TB_BTN_W ? TB_BTN_W : w;
}

static int tb_x(int a)
{
    int x = 76;
    for (int i = 0; i < a; i++) if (win[i].open) x += tb_w() + 2;
    return x;
}

static int taskbar_button_at(int mx, int my)
{
    for (int a = 0; a < APP_COUNT; a++)
        if (win[a].open && IN_RECT(mx, my, tb_x(a), TB_Y, tb_w(), 11)) return a;
    return -1;
}

/* ---------------- desktop icons ---------------- */
#define ICON_X(i)  (8 + ((i) / 4) * 48)
#define ICON_Y(i)  (8 + ((i) % 4) * 46)
static const char *icon_names[APP_ICON_COUNT] = {
    "Notes", "Files", "Paint", "Term", "Calc", "Snake", "Config"
};

static void draw_icon(int i, int x, int y)
{
    switch (i) {
    case 0:
        vga_rect(x + 8, y + 1, 18, 24, C_WHITE);
        vga_frame(x + 8, y + 1, 18, 24, C_BLACK);
        for (int l = 0; l < 4; l++) vga_hline(x + 11, y + 7 + l * 4, 12, C_DGRAY);
        break;
    case 1:
        vga_rect(x + 3, y + 4, 12, 5, C_BROWN);
        vga_rect(x + 3, y + 8, 26, 17, C_YELLOW);
        vga_frame(x + 3, y + 8, 26, 17, C_BROWN);
        break;
    case 2:
        vga_rect(x + 3, y + 4, 26, 21, C_LGRAY);
        vga_frame(x + 3, y + 4, 26, 21, C_BLACK);
        vga_rect(x + 7, y + 8, 5, 5, C_RED);
        vga_rect(x + 14, y + 8, 5, 5, C_LGREEN);
        vga_rect(x + 21, y + 8, 5, 5, C_LBLUE);
        vga_rect(x + 10, y + 16, 5, 5, C_YELLOW);
        break;
    case 3:
        vga_rect(x + 3, y + 4, 26, 21, C_BLACK);
        vga_frame(x + 3, y + 4, 26, 21, C_LGRAY);
        vga_text(x + 8, y + 11, ">_", C_LGREEN);
        break;
    case 4:
        vga_rect(x + 7, y + 2, 18, 24, C_LGRAY);
        vga_frame(x + 7, y + 2, 18, 24, C_BLACK);
        vga_rect(x + 9, y + 4, 14, 6, C_LGREEN);
        for (int r = 0; r < 3; r++)
            for (int c = 0; c < 3; c++)
                vga_rect(x + 10 + c * 5, y + 13 + r * 4, 3, 3, C_DGRAY);
        break;
    case 5:
        vga_rect(x + 3, y + 17, 7, 7, C_GREEN);
        vga_rect(x + 10, y + 17, 7, 7, C_GREEN);
        vga_rect(x + 17, y + 17, 7, 7, C_GREEN);
        vga_rect(x + 17, y + 10, 7, 7, C_GREEN);
        vga_rect(x + 17, y + 3, 7, 7, C_GREEN);
        vga_rect(x + 24, y + 3, 6, 7, C_LGREEN);
        vga_pixel(x + 27, y + 5, C_BLACK);
        break;
    case 6:
        vga_rect(x + 14, y + 1, 4, 26, C_DGRAY);
        vga_rect(x + 3, y + 12, 26, 4, C_DGRAY);
        vga_disc(x + 16, y + 14, 9, C_DGRAY);
        vga_disc(x + 16, y + 14, 4, C_LGRAY);
        break;
    }
}

static void draw_desktop(void)
{
    int desk_h = SCREEN_H - TASKBAR_H;
    if (wallpaper == 1) {
        vga_blit(0, 0, WALL_W, WALL_H, wallpaper_pixels);
    } else {
        for (int y = 0; y < desk_h; y++)
            vga_hline(0, y, SCREEN_W, (u8)(C_DESK0 + y * C_DESK_COUNT / desk_h));
    }
    for (int i = 0; i < APP_ICON_COUNT; i++) {
        int x = ICON_X(i), y = ICON_Y(i);
        draw_icon(i, x, y);
        int tx = x + (32 - 8 * k_strlen(icon_names[i])) / 2;
        vga_text(tx + 1, y + 29, icon_names[i], C_BLACK);
        vga_text(tx, y + 28, icon_names[i], C_WHITE);
    }
}

static void draw_window(int a, int focused)
{
    const App *ap = apps[a];
    int x = win[a].x, y = win[a].y, w = ap->w, h = ap->h;

    vga_rect(x + 3, y + 3, w, h, C_SHADOW);
    vga_rect(x, y, w, h, C_WINDOW);
    vga_frame(x, y, w, h, C_BLACK);
    vga_rect(x + 1, y + 1, w - 2, TITLE_H - 1, focused ? C_TITLE : C_TITLE_IDLE);
    vga_text(x + 5, y + 2, ap->title, C_WHITE);
    vga_rect(x + w - 11, y + 2, 9, 9, C_RED);
    vga_char(x + w - 11, y + 2, 'x', C_WHITE);

    vga_set_clip(x + 1, y + TITLE_H, w - 2, h - TITLE_H - 1);
    ap->draw(x + 1, y + TITLE_H, w - 2, h - TITLE_H - 1);
    vga_reset_clip();
}

static void draw_taskbar(void)
{
    int top = SCREEN_H - TASKBAR_H;
    vga_rect(0, top, SCREEN_W, TASKBAR_H, C_TASKBAR);
    vga_hline(0, top, SCREEN_W, C_ACCENT);

    vga_rect(START_X, TB_Y, START_W, 11, menu_open ? C_YELLOW : C_ACCENT);
    vga_disc(START_X + 7, TB_Y + 5, 3, C_YELLOW);
    vga_text(START_X + 12, TB_Y + 2, "Solaria", C_BLACK);

    for (int a = 0; a < APP_COUNT; a++) {
        if (!win[a].open) continue;
        int focused = (zn > 0 && zord[zn - 1] == a);
        vga_rect(tb_x(a), TB_Y, tb_w(), 11, focused ? C_SELECT : C_DGRAY);
        vga_set_clip(tb_x(a), TB_Y, tb_w(), 11);
        vga_text(tb_x(a) + 3, TB_Y + 2, apps[a]->title, C_WHITE);
        vga_reset_clip();
    }
    vga_text(SCREEN_W - 44, TB_Y + 2, clock_str, C_WHITE);
}

static void draw_menu(void)
{
    vga_rect(MENU_X + 2, MENU_Y + 2, MENU_W, MENU_H, C_SHADOW);
    vga_rect(MENU_X, MENU_Y, MENU_W, MENU_H, C_PANEL);
    vga_frame(MENU_X, MENU_Y, MENU_W, MENU_H, C_BLACK);
    vga_rect(MENU_X + 1, MENU_Y + 1, 3, MENU_H - 2, C_ACCENT);
    int hover = menu_hit(mouse.x, mouse.y);
    for (int i = 0; i < MENU_COUNT; i++) {
        int iy = MENU_Y + 2 + i * MENU_ITEM_H;
        if (i == hover) vga_rect(MENU_X + 4, iy, MENU_W - 5, MENU_ITEM_H, C_SELECT);
        vga_text(MENU_X + 10, iy + 2, menu_items[i], i == hover ? C_WHITE : C_TEXT);
    }
}

static const char *cursor_img[13] = {
    "#           ",
    "##          ",
    "#.#         ",
    "#..#        ",
    "#...#       ",
    "#....#      ",
    "#.....#     ",
    "#......#    ",
    "#...####    ",
    "#.#.#       ",
    "##.#.#      ",
    "#  #.#      ",
    "    ##      "
};

static void draw_cursor(void)
{
    for (int r = 0; r < 13; r++)
        for (int c = 0; c < 12; c++) {
            char ch = cursor_img[r][c];
            if (ch == '#') vga_pixel(mouse.x + c, mouse.y + r, C_BLACK);
            else if (ch == '.') vga_pixel(mouse.x + c, mouse.y + r, C_WHITE);
        }
}

static void render(void)
{
    draw_desktop();
    for (int i = 0; i < zn; i++) draw_window(zord[i], i == zn - 1);
    draw_taskbar();
    if (menu_open) draw_menu();
    draw_cursor();
    vga_flip();
}

/* ---------------- input handling ---------------- */
static void handle_mouse(int moved, int changed)
{
    int mx = mouse.x, my = mouse.y;
    int down = mouse.buttons & 1;
    int pressed = down && !prev_down;

    if (pressed) {
        int consumed = 0;

        if (menu_open) {                       /* any click closes the menu */
            int item = menu_hit(mx, my);
            menu_open = 0;
            consumed = 1;
            if (item >= 0) run_menu_item(item);
        } else if (IN_RECT(mx, my, START_X, TB_Y, START_W, 11)) {
            menu_open = 1;
            consumed = 1;
        }

        if (!consumed && my >= SCREEN_H - TASKBAR_H) {
            int a = taskbar_button_at(mx, my);
            if (a >= 0) wm_open(a);
            consumed = 1;
        }

        for (int i = zn - 1; !consumed && i >= 0; i--) {
            int a = zord[i];
            const App *ap = apps[a];
            int wx = win[a].x, wy = win[a].y;
            if (!IN_RECT(mx, my, wx, wy, ap->w, ap->h)) continue;
            consumed = 1;
            wm_open(a);                        /* raise */
            if (my < wy + TITLE_H) {
                if (IN_RECT(mx, my, wx + ap->w - 11, wy + 2, 9, 9)) {
                    wm_close(a);
                } else {
                    drag = a;
                    drag_ox = mx - wx;
                    drag_oy = my - wy;
                }
            } else if (ap->mouse) {
                capture = a;
                ap->mouse(mx - (wx + 1), my - (wy + TITLE_H), 1, 1);
            }
        }

        for (int i = 0; !consumed && i < APP_ICON_COUNT; i++) {
            if (IN_RECT(mx, my, ICON_X(i), ICON_Y(i), 32, 38)) {
                wm_open(i);
                consumed = 1;
            }
        }
    } else if (down && moved) {
        if (drag >= 0) {
            const App *ap = apps[drag];
            int nx = mx - drag_ox, ny = my - drag_oy;
            if (nx < 48 - ap->w) nx = 48 - ap->w;
            if (nx > SCREEN_W - 48) nx = SCREEN_W - 48;
            if (ny < 0) ny = 0;
            if (ny > SCREEN_H - TASKBAR_H - TITLE_H) ny = SCREEN_H - TASKBAR_H - TITLE_H;
            win[drag].x = nx;
            win[drag].y = ny;
        } else if (capture >= 0 && apps[capture]->mouse) {
            apps[capture]->mouse(mx - (win[capture].x + 1),
                                 my - (win[capture].y + TITLE_H), 1, 0);
        }
    }

    if (!down && prev_down) {                  /* button released */
        if (capture >= 0 && apps[capture]->mouse)
            apps[capture]->mouse(mx - (win[capture].x + 1),
                                 my - (win[capture].y + TITLE_H), 0, 0);
        drag = -1;
        capture = -1;
    }

    prev_down = down;
    if (moved || changed) dirty = 1;
}

static void handle_keys(void)
{
    int k;
    while ((k = key_get()) >= 0) {
        dirty = 1;
        if (k == KEY_F1) wm_open(APP_NOTES);
        else if (k == KEY_F2) wm_open(APP_FILES);
        else if (k == KEY_F3) wm_open(APP_PAINT);
        else if (k == KEY_F4) wm_open(APP_ABOUT);
        else if (k == KEY_F5) wm_open(APP_TERMINAL);
        else if (k == KEY_F6) wm_open(APP_CALC);
        else if (k == KEY_F7) wm_open(APP_GAME);
        else if (k == 27) {
            if (menu_open) menu_open = 0;
            else if (zn > 0) wm_close(zord[zn - 1]);
        } else if (zn > 0) {
            const App *ap = apps[zord[zn - 1]];
            if (ap->key) ap->key(k);
        }
    }
}

static void set_theme(void)
{
    vga_set_palette(C_TITLE,      12, 26, 52);
    vga_set_palette(C_TITLE_IDLE, 26, 28, 34);
    vga_set_palette(C_TASKBAR,     8,  9, 16);
    vga_set_palette(C_ACCENT,     63, 38,  8);
    vga_set_palette(C_WINDOW,     60, 60, 58);
    vga_set_palette(C_PANEL,      50, 51, 54);
    vga_set_palette(C_TEXT,        6,  6, 10);
    vga_set_palette(C_SHADOW,     20, 20, 26);
    vga_set_palette(C_SELECT,     14, 34, 58);
    /* sunset gradient for the desktop: indigo at the top, orange at the bottom */
    for (int i = 0; i < C_DESK_COUNT; i++)
        vga_set_palette((u8)(C_DESK0 + i), (u8)(8 + (i * 50) / 31),
                        (u8)(8 + (i * 22) / 31), (u8)(44 - (i * 30) / 31));
}

static void load_wallpaper_palette(void)
{
    for (int i = 0; i < 192; i++)
        vga_set_palette((u8)(WALL_PAL0 + i), wallpaper_palette[i * 3],
                        wallpaper_palette[i * 3 + 1], wallpaper_palette[i * 3 + 2]);
}

static void splash(void)
{
    int h, m, s;
    draw_desktop();
    vga_disc(SCREEN_W / 2, 66, 30, C_ACCENT);
    vga_disc(SCREEN_W / 2, 66, 22, C_YELLOW);
    vga_text_scaled(52, 112, "SolariaOS", C_WHITE, 3);
    vga_text(116, 150, "Loading...", C_WHITE);
    vga_flip();

    rtc_get(&h, &m, &s);
    int start = h * 3600 + m * 60 + s;
    for (int i = 0; i < 200000; i++) {         /* wait about two seconds */
        rtc_get(&h, &m, &s);
        int now = h * 3600 + m * 60 + s;
        if ((now - start + 86400) % 86400 >= 2) break;
    }
}

/* ===================================================================== */
/*  Kernel entry point (must be first in the image: see linker.ld)        */
/* ===================================================================== */
void __attribute__((section(".text.entry"))) kernel_main(void)
{
    memset(_bss_start, 0, (unsigned long)(_bss_end - _bss_start));

    vga_init();
    set_theme();
    load_wallpaper_palette();
    drivers_init();
    fs_init();

    for (int i = 0; i < APP_COUNT; i++)
        if (apps[i]->init) apps[i]->init();

    win[APP_NOTES].x = 70;    win[APP_NOTES].y = 10;
    win[APP_FILES].x = 90;    win[APP_FILES].y = 28;
    win[APP_PAINT].x = 60;    win[APP_PAINT].y = 6;
    win[APP_TERMINAL].x = 36; win[APP_TERMINAL].y = 14;
    win[APP_CALC].x = 110;    win[APP_CALC].y = 10;
    win[APP_GAME].x = 80;     win[APP_GAME].y = 24;
    win[APP_SETTINGS].x = 60; win[APP_SETTINGS].y = 24;
    win[APP_ABOUT].x = 62;    win[APP_ABOUT].y = 52;

    splash();

    notes_open_file(fs_find("README.TXT"));
    wm_open(APP_NOTES);

    unsigned loops = 0;
    int last_sec = -1;
    for (;;) {
        int ox = mouse.x, oy = mouse.y, ob = mouse.buttons;
        drivers_poll();
        handle_mouse(mouse.x != ox || mouse.y != oy, mouse.buttons != ob);
        handle_keys();

        uptime_ms();                           /* keeps the PIT reading in sync */
        for (int a = 0; a < APP_COUNT; a++)
            if (win[a].open && apps[a]->tick && apps[a]->tick()) dirty = 1;

        if ((loops++ & 0x1FFF) == 0) {         /* refresh the clock now and then */
            int h, m, s;
            rtc_get(&h, &m, &s);
            if (s != last_sec) {
                last_sec = s;
                clock_str[0] = (char)('0' + h / 10); clock_str[1] = (char)('0' + h % 10);
                clock_str[2] = ':';
                clock_str[3] = (char)('0' + m / 10); clock_str[4] = (char)('0' + m % 10);
                clock_str[5] = 0;
                dirty = 1;
            }
        }

        if (dirty) {
            dirty = 0;
            render();
        }
        asm volatile("pause");
    }
}
