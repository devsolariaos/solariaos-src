/* notes-app.c - SolariaOS text editor.
 * Type with the keyboard, move with Left/Right/Home/End, Backspace/Delete to erase.
 * "Save" writes the text to the RAM file system, "New" starts an empty note.
 */
#include "solaria.h"

#define NOTES_MAX   FS_DATA_MAX
#define TOOLBAR_H   14
#define STATUS_H    10
#define LINE_H      9

static char buf[NOTES_MAX + 1];
static int  len, cur;
static char cur_name[FS_NAME_LEN];
static char status[40];

static void set_status(const char *a, const char *b)
{
    int n = 0;
    while (*a && n < 39) status[n++] = *a++;
    while (b && *b && n < 39) status[n++] = *b++;
    status[n] = 0;
}

static void notes_init(void)
{
    len = 0;
    cur = 0;
    buf[0] = 0;
    cur_name[0] = 0;
    set_status("New note", 0);
}

void notes_open_file(int slot)
{
    if (slot < 0 || slot >= FS_MAX_FILES || !ramfs[slot].used) return;
    len = ramfs[slot].size;
    if (len > NOTES_MAX) len = NOTES_MAX;
    memcpy(buf, ramfs[slot].data, (unsigned long)len);
    buf[len] = 0;
    cur = len;
    k_strncpy(cur_name, ramfs[slot].name, FS_NAME_LEN);
    set_status("Opened ", cur_name);
}

static void note_new(void)
{
    len = 0;
    cur = 0;
    buf[0] = 0;
    cur_name[0] = 0;
    set_status("New note", 0);
}

static void note_save(void)
{
    if (!cur_name[0]) {                         /* pick a free NOTEn.TXT name */
        for (int n = 1; n < 100; n++) {
            char num[12], name[FS_NAME_LEN];
            k_itoa(n, num);
            int p = 0;
            const char *pre = "NOTE", *suf = ".TXT";
            while (*pre) name[p++] = *pre++;
            for (int i = 0; num[i]; i++) name[p++] = num[i];
            while (*suf) name[p++] = *suf++;
            name[p] = 0;
            if (fs_find(name) < 0) { k_strncpy(cur_name, name, FS_NAME_LEN); break; }
        }
        if (!cur_name[0]) { set_status("No free name", 0); return; }
    }
    if (fs_write(cur_name, buf, len) < 0) set_status("Disk full!", 0);
    else set_status("Saved ", cur_name);
}

static void notes_draw(int x, int y, int w, int h)
{
    /* toolbar */
    vga_rect(x, y, w, TOOLBAR_H, C_PANEL);
    ui_button(x + 3, y + 2, 40, 11, "New", 0);
    ui_button(x + 47, y + 2, 40, 11, "Save", 0);
    vga_text(x + 94, y + 4, cur_name[0] ? cur_name : "(untitled)", C_TEXT);

    /* text area */
    int ax = x + 2, ay = y + TOOLBAR_H, aw = w - 4, ah = h - TOOLBAR_H - STATUS_H;
    vga_rect(ax, ay, aw, ah, C_WHITE);
    vga_frame(ax, ay, aw, ah, C_DGRAY);
    int cols = (aw - 6) / 8;
    int rows = (ah - 4) / LINE_H;

    /* pass 1: find the caret position */
    int col = 0, row = 0, ccol = 0, crow = 0;
    for (int i = 0;; i++) {
        int c = (i < len) ? buf[i] : 0;
        if (c != '\n' && col >= cols) { row++; col = 0; }
        if (i == cur) { ccol = col; crow = row; }
        if (i >= len) break;
        if (c == '\n') { row++; col = 0; } else col++;
    }
    int top = crow >= rows ? crow - rows + 1 : 0;

    /* pass 2: draw the visible part */
    col = 0; row = 0;
    for (int i = 0; i < len; i++) {
        char c = buf[i];
        if (c != '\n' && col >= cols) { row++; col = 0; }
        if (c == '\n') { row++; col = 0; continue; }
        if (row >= top && row < top + rows)
            vga_char(ax + 3 + col * 8, ay + 2 + (row - top) * LINE_H, c, C_TEXT);
        col++;
    }
    vga_vline(ax + 3 + ccol * 8, ay + 2 + (crow - top) * LINE_H, 9, C_BLUE);

    /* status bar */
    vga_rect(x, y + h - STATUS_H, w, STATUS_H, C_PANEL);
    vga_text(x + 3, y + h - STATUS_H + 1, status, C_TEXT);
    char cnt[24];
    k_itoa(len, cnt);
    int n = k_strlen(cnt);
    cnt[n++] = '/';
    k_itoa(NOTES_MAX, cnt + n);
    vga_text(x + w - 8 * k_strlen(cnt) - 3, y + h - STATUS_H + 1, cnt, C_DGRAY);
}

static void notes_key(int k)
{
    if (k == KEY_LEFT)       { if (cur > 0) cur--; }
    else if (k == KEY_RIGHT) { if (cur < len) cur++; }
    else if (k == KEY_HOME)  { while (cur > 0 && buf[cur - 1] != '\n') cur--; }
    else if (k == KEY_END)   { while (cur < len && buf[cur] != '\n') cur++; }
    else if (k == 8) {
        if (cur > 0) {
            memmove(buf + cur - 1, buf + cur, (unsigned long)(len - cur));
            len--; cur--;
        }
    } else if (k == KEY_DEL) {
        if (cur < len) {
            memmove(buf + cur, buf + cur + 1, (unsigned long)(len - cur - 1));
            len--;
        }
    } else if (k == '\n' || k == '\t' || (k >= 32 && k < 127)) {
        if (len >= NOTES_MAX) { set_status("Buffer full", 0); return; }
        memmove(buf + cur + 1, buf + cur, (unsigned long)(len - cur));
        buf[cur] = (k == '\t') ? ' ' : (char)k;
        len++; cur++;
    }
    buf[len] = 0;
}

static void notes_mouse(int rx, int ry, int down, int pressed)
{
    (void)down;
    if (!pressed) return;
    if (IN_RECT(rx, ry, 3, 2, 40, 11)) note_new();
    else if (IN_RECT(rx, ry, 47, 2, 40, 11)) note_save();
}

const App notes_app = { "Notes", 240, 150, notes_init, notes_draw, notes_key, notes_mouse, 0 };
