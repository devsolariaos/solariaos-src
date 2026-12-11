/* files-app.c - SolariaOS file manager for the RAM file system.
 * Click a file to select it, click it again (or press Open / Enter) to edit it in Notes.
 */
#include "solaria.h"

#define ROWS    8
#define LIST_Y  12
#define ROW_H   10
#define BTN_Y   96

static int sel, scroll;

static void clamp_view(void)
{
    int n = fs_count();
    if (n == 0) { sel = 0; scroll = 0; return; }
    if (sel >= n) sel = n - 1;
    if (sel < 0) sel = 0;
    if (sel < scroll) scroll = sel;
    if (sel >= scroll + ROWS) scroll = sel - ROWS + 1;
    if (scroll < 0) scroll = 0;
}

static void open_selected(void)
{
    int slot = fs_nth(sel);
    if (slot < 0) return;
    notes_open_file(slot);
    wm_open(APP_NOTES);
}

static void delete_selected(void)
{
    int slot = fs_nth(sel);
    if (slot < 0) return;
    fs_delete(slot);
    clamp_view();
}

static void files_init(void)
{
    sel = 0;
    scroll = 0;
}

static void files_draw(int x, int y, int w, int h)
{
    clamp_view();

    vga_rect(x, y, w, 11, C_PANEL);
    vga_text(x + 4, y + 2, "Name", C_TEXT);
    vga_text(x + w - 44, y + 2, "Size", C_TEXT);

    vga_rect(x + 2, y + LIST_Y, w - 4, ROWS * ROW_H, C_WHITE);
    vga_frame(x + 2, y + LIST_Y, w - 4, ROWS * ROW_H, C_DGRAY);

    int total = fs_count(), bytes = 0;
    for (int r = 0; r < ROWS; r++) {
        int n = scroll + r;
        int slot = fs_nth(n);
        if (slot < 0) break;
        int ry = y + LIST_Y + r * ROW_H;
        u8 fg = C_TEXT;
        if (n == sel) { vga_rect(x + 3, ry, w - 6, ROW_H, C_SELECT); fg = C_WHITE; }
        vga_text(x + 6, ry + 1, ramfs[slot].name, fg);
        char num[16];
        k_itoa(ramfs[slot].size, num);
        vga_text(x + w - 8 * (k_strlen(num) + 1) - 6, ry + 1, num, fg);
        vga_text(x + w - 14, ry + 1, "B", fg);
    }
    for (int i = 0; i < FS_MAX_FILES; i++) if (ramfs[i].used) bytes += ramfs[i].size;

    ui_button(x + 3,   y + BTN_Y, 44, 12, "Open", 0);
    ui_button(x + 51,  y + BTN_Y, 52, 12, "Delete", 0);
    ui_button(x + 107, y + BTN_Y, 24, 12, "Up", 0);
    ui_button(x + 135, y + BTN_Y, 24, 12, "Dn", 0);

    vga_rect(x, y + h - 10, w, 10, C_PANEL);
    char s1[16], s2[16], line[48];
    k_itoa(total, s1);
    k_itoa(bytes, s2);
    int p = 0;
    for (int i = 0; s1[i]; i++) line[p++] = s1[i];
    const char *a = total == 1 ? " file, " : " files, ";
    while (*a) line[p++] = *a++;
    for (int i = 0; s2[i]; i++) line[p++] = s2[i];
    const char *b = " bytes";
    while (*b) line[p++] = *b++;
    line[p] = 0;
    vga_text(x + 4, y + h - 9, line, C_TEXT);
}

static void files_key(int k)
{
    if (k == KEY_UP) sel--;
    else if (k == KEY_DOWN) sel++;
    else if (k == '\n') open_selected();
    else if (k == KEY_DEL) delete_selected();
    clamp_view();
}

static void files_mouse(int rx, int ry, int down, int pressed)
{
    (void)down;
    if (!pressed) return;

    if (IN_RECT(rx, ry, 2, LIST_Y, 200, ROWS * ROW_H)) {
        int n = scroll + (ry - LIST_Y) / ROW_H;
        if (n < fs_count()) {
            if (n == sel) open_selected();
            else sel = n;
        }
    } else if (IN_RECT(rx, ry, 3, BTN_Y, 44, 12))   open_selected();
    else if (IN_RECT(rx, ry, 51, BTN_Y, 52, 12))    delete_selected();
    else if (IN_RECT(rx, ry, 107, BTN_Y, 24, 12))   { sel--; clamp_view(); }
    else if (IN_RECT(rx, ry, 135, BTN_Y, 24, 12))   { sel++; clamp_view(); }
}

const App files_app = { "Files", 204, 140, files_init, files_draw, files_key, files_mouse, 0 };
