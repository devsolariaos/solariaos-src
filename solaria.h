/* solaria.h - shared declarations for SolariaOS (C and C++) */
#ifndef SOLARIA_H
#define SOLARIA_H

#ifdef __cplusplus
extern "C" {
#endif

typedef unsigned char  u8;
typedef unsigned short u16;
typedef unsigned int   u32;

/* ---------- screen ---------- */
#define SCREEN_W   320
#define SCREEN_H   200
#define TITLE_H    12      /* window title bar height   */
#define TASKBAR_H  14      /* bottom taskbar height     */

/* Palette: 0-15 are the standard VGA colours, the rest is the SolariaOS theme */
enum {
    C_BLACK, C_BLUE, C_GREEN, C_CYAN, C_RED, C_MAGENTA, C_BROWN, C_LGRAY,
    C_DGRAY, C_LBLUE, C_LGREEN, C_LCYAN, C_LRED, C_LMAGENTA, C_YELLOW, C_WHITE,
    C_TITLE = 16, C_TITLE_IDLE, C_TASKBAR, C_ACCENT, C_WINDOW, C_PANEL,
    C_TEXT, C_SHADOW, C_SELECT,
    C_DESK0 = 32, C_DESK_COUNT = 32            /* desktop gradient 32..63 */
};

#define IN_RECT(px, py, x, y, w, h) \
    ((px) >= (x) && (px) < (x) + (w) && (py) >= (y) && (py) < (y) + (h))

/* ---------- keys ---------- */
#define KEY_F1    0x101
#define KEY_F2    0x102
#define KEY_F3    0x103
#define KEY_F4    0x104
#define KEY_F5    0x105
#define KEY_F6    0x106
#define KEY_F7    0x107
#define KEY_UP    0x110
#define KEY_DOWN  0x111
#define KEY_LEFT  0x112
#define KEY_RIGHT 0x113
#define KEY_DEL   0x114
#define KEY_HOME  0x115
#define KEY_END   0x116

/* ---------- drivers.cpp ---------- */
typedef struct { int x, y, buttons; } MouseState;
extern MouseState mouse;

u8   inb(u16 port);
void outb(u16 port, u8 v);
u16  inw(u16 port);
void outw(u16 port, u16 v);
void drivers_init(void);
void drivers_poll(void);                 /* read pending keyboard / mouse bytes */
int  key_get(void);                      /* next key code or -1 */
void rtc_get(int *h, int *m, int *s);
u32  entropy(void);                      /* PIT + RTC based random seed */
u32  uptime_ms(void);                    /* PIT based, call often (at least every 50 ms) */
void system_reboot(void);
void system_shutdown(void);

/* ---------- vga.cpp ---------- */
void vga_init(void);
void vga_set_palette(u8 idx, u8 r, u8 g, u8 b);   /* 6-bit components */
void vga_set_clip(int x, int y, int w, int h);
void vga_reset_clip(void);
void vga_clear(u8 c);
void vga_pixel(int x, int y, u8 c);
void vga_hline(int x, int y, int w, u8 c);
void vga_vline(int x, int y, int h, u8 c);
void vga_rect(int x, int y, int w, int h, u8 c);
void vga_frame(int x, int y, int w, int h, u8 c);
void vga_disc(int cx, int cy, int r, u8 c);
void vga_char(int x, int y, char ch, u8 fg);
void vga_text(int x, int y, const char *s, u8 fg);
void vga_text_scaled(int x, int y, const char *s, u8 fg, int scale);
void vga_blit(int x, int y, int w, int h, const u8 *src);
void vga_flip(void);
void ui_button(int x, int y, int w, int h, const char *label, int active);

/* ---------- kernel.c: helpers ---------- */
void *memset(void *d, int c, unsigned long n);
void *memcpy(void *d, const void *s, unsigned long n);
void *memmove(void *d, const void *s, unsigned long n);
int   k_strlen(const char *s);
int   k_strcmp(const char *a, const char *b);
void  k_strncpy(char *dst, const char *src, int n);   /* always NUL-terminates */
void  k_itoa(int v, char *out);

/* ---------- kernel.c: RAM file system ---------- */
#define FS_MAX_FILES 16
#define FS_NAME_LEN  13
#define FS_DATA_MAX  1024

typedef struct {
    int  used;
    int  size;
    char name[FS_NAME_LEN];
    char data[FS_DATA_MAX];
} RamFile;

extern RamFile ramfs[FS_MAX_FILES];
int  fs_find(const char *name);
int  fs_write(const char *name, const char *data, int size);   /* slot or -1 */
void fs_delete(int slot);
int  fs_count(void);
int  fs_nth(int n);                                            /* slot of n-th file */

/* ---------- applications ---------- */
typedef struct {
    const char *title;
    int w, h;                                   /* outer window size */
    void (*init)(void);
    void (*draw)(int x, int y, int w, int h);   /* absolute content rectangle */
    void (*key)(int key);
    void (*mouse)(int rx, int ry, int down, int pressed); /* content-relative */
    int  (*tick)(void);                         /* optional, returns 1 to request a redraw */
} App;

/* APP_ICON_COUNT apps get a desktop icon (in this order) */
enum { APP_NOTES, APP_FILES, APP_PAINT, APP_TERMINAL, APP_CALC, APP_GAME,
       APP_SETTINGS, APP_ABOUT, APP_COUNT };
#define APP_ICON_COUNT 7

extern const App notes_app;     /* notes-app.c */
extern const App files_app;     /* files-app.c */
extern const App paint_app;     /* paint-app.c */
extern const App terminal_app;  /* terminal-app.c */
extern const App calc_app;      /* calc-app.c */
extern const App game_app;      /* game-app.c (Snake) */
extern const App settings_app;  /* settings-app.c */

/* wallpaper.c (generated) + kernel.c */
#define WALL_W 320
#define WALL_H 186
#define WALL_PAL0 64
extern const u8 wallpaper_pixels[WALL_W * WALL_H];
extern const u8 wallpaper_palette[192 * 3];
/* boot-ui.c: boot manager, animation, panic; bootcfg.c: embedded config/solaria.cfg */
extern const char bootcfg_text[];
const char *cfg_get(const char *key, const char *def);   /* valid until the next call */
int  cfg_int(const char *key, int def);
int  boot_sequence(void);       /* returns 1 for safe mode */
void kernel_panic(const char *reason);

int  wallpaper_get(void);       /* 0 = sunset gradient, 1 = neon image */
void wallpaper_set(int n);

void notes_open_file(int slot);
void wm_open(int app);          /* kernel.c: open / raise a window */

#ifdef __cplusplus
}
#endif
#endif
