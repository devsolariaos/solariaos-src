/* terminal-app.c - SolariaOS terminal with a tiny shell ("solsh").
 * Commands: help, neofetch, time, clear, echo, ls, cat, uname, whoami, reboot, shutdown
 */
#include "solaria.h"

#define COLS     34
#define ROWS     14          /* visible rows, the last one is the prompt */
#define HIST     64
#define PROMPT   "sol$ "
#define INPUT_MAX 28

static char text[HIST][COLS];
static u8   colr[HIST][COLS];
static int  done, ccol;                 /* finished lines, column in the current line */
static u8   pen = C_WHITE;
static char input[INPUT_MAX + 1];
static int  ilen;

static void clear_line(int n)
{
    memset(text[n % HIST], 0, COLS);
    memset(colr[n % HIST], C_WHITE, COLS);
}

static void put(char c)
{
    if (c == '\n') { done++; ccol = 0; clear_line(done); return; }
    if (ccol >= COLS) { done++; ccol = 0; clear_line(done); }
    text[done % HIST][ccol] = c;
    colr[done % HIST][ccol] = pen;
    ccol++;
}

static void say(const char *s, u8 color)
{
    pen = color;
    while (*s) put(*s++);
}

static void term_init(void)
{
    done = 0; ccol = 0; ilen = 0; input[0] = 0;
    clear_line(0);
    say("SolariaOS terminal\n", C_YELLOW);
    say("Type 'help' for commands.\n", C_LGRAY);
}

static void two(int v, char *out) { out[0] = (char)('0' + v / 10); out[1] = (char)('0' + v % 10); }

static void cmd_neofetch(void)
{
    static const char *logo[5] = {
        "    \\ | /    ",
        "  -- ,-. --  ",
        "  --(   )--  ",
        "  -- `-' --  ",
        "    / | \\    "
    };
    char files[24], info[8][24];
    k_itoa(fs_count(), files);
    k_strncpy(info[0], "user@solaria", 24);
    k_strncpy(info[1], "------------", 24);
    k_strncpy(info[2], "OS: SolariaOS 1.0", 24);
    k_strncpy(info[3], "Kernel: solaria-c", 24);
    k_strncpy(info[4], "Arch: i386", 24);
    k_strncpy(info[5], "Shell: solsh", 24);
    k_strncpy(info[6], "Display: 320x200", 24);
    k_strncpy(info[7], "Files: ", 24);
    int n = k_strlen(info[7]);
    k_strncpy(info[7] + n, files, 24 - n);
    n = k_strlen(info[7]);
    k_strncpy(info[7] + n, " in RAM", 24 - n);

    for (int i = 0; i < 8; i++) {
        if (i < 5) say(logo[i], C_YELLOW); else say("             ", C_YELLOW);
        say(info[i], i == 0 ? C_LCYAN : (i == 1 ? C_DGRAY : C_WHITE));
        put('\n');
    }
}

static void cmd_time(void)
{
    int h, m, s;
    char t[9];
    rtc_get(&h, &m, &s);
    two(h, t); t[2] = ':'; two(m, t + 3); t[5] = ':'; two(s, t + 6); t[8] = 0;
    say("Time: ", C_LGRAY);
    say(t, C_WHITE);
    put('\n');
}

static void cmd_ls(void)
{
    int n = fs_count();
    for (int i = 0; i < n; i++) {
        RamFile *f = &ramfs[fs_nth(i)];
        char num[16];
        k_itoa(f->size, num);
        say(f->name, C_WHITE);
        for (int p = k_strlen(f->name); p < 14; p++) put(' ');
        say(num, C_LGRAY);
        say(" B\n", C_LGRAY);
    }
    if (n == 0) say("(no files)\n", C_LGRAY);
}

static void cmd_cat(const char *name)
{
    int slot = fs_find(name);
    if (!name[0]) { say("usage: cat FILE\n", C_LRED); return; }
    if (slot < 0) { say("cat: no such file\n", C_LRED); return; }
    pen = C_WHITE;
    for (int i = 0; i < ramfs[slot].size; i++) put(ramfs[slot].data[i]);
    put('\n');
}

static void run(char *line)
{
    char *arg = line;
    while (*arg && *arg != ' ') arg++;
    if (*arg) { *arg++ = 0; while (*arg == ' ') arg++; }

    if (!line[0]) return;
    else if (!k_strcmp(line, "help")) {
        say("help neofetch time clear\n", C_LGREEN);
        say("echo ls cat uname whoami\n", C_LGREEN);
        say("reboot shutdown panic\n", C_LGREEN);
    }
    else if (!k_strcmp(line, "neofetch")) cmd_neofetch();
    else if (!k_strcmp(line, "time"))     cmd_time();
    else if (!k_strcmp(line, "clear"))    { done = 0; ccol = 0; clear_line(0); }
    else if (!k_strcmp(line, "echo"))     { say(arg, C_WHITE); put('\n'); }
    else if (!k_strcmp(line, "ls"))       cmd_ls();
    else if (!k_strcmp(line, "cat"))      cmd_cat(arg);
    else if (!k_strcmp(line, "uname"))    say("SolariaOS 1.0 i386\n", C_WHITE);
    else if (!k_strcmp(line, "whoami"))   say("user\n", C_WHITE);
    else if (!k_strcmp(line, "reboot"))   system_reboot();
    else if (!k_strcmp(line, "shutdown")) system_shutdown();
    else if (!k_strcmp(line, "panic"))    kernel_panic("Manually triggered from terminal");
    else {
        say("solsh: ", C_LRED);
        say(line, C_LRED);
        say(": not found\n", C_LRED);
    }
}

static void term_key(int k)
{
    if (k == 8) {
        if (ilen > 0) input[--ilen] = 0;
    } else if (k == '\n') {
        char line[INPUT_MAX + 1];
        k_strncpy(line, input, INPUT_MAX + 1);
        if (ccol > 0) put('\n');
        say(PROMPT, C_LGREEN);
        say(input, C_WHITE);
        put('\n');
        ilen = 0; input[0] = 0;
        run(line);
    } else if (k >= 32 && k < 127 && ilen < INPUT_MAX) {
        input[ilen++] = (char)k;
        input[ilen] = 0;
    }
}

static void term_draw(int x, int y, int w, int h)
{
    vga_rect(x, y, w, h, C_BLACK);
    int shown = done + (ccol > 0 ? 1 : 0);
    int start = shown - (ROWS - 1);
    if (start < 0) start = 0;
    int row = 0;
    for (int l = start; l < shown; l++, row++)
        for (int c = 0; c < COLS; c++)
            if (text[l % HIST][c])
                vga_char(x + 3 + c * 8, y + 2 + row * 9, text[l % HIST][c], colr[l % HIST][c]);
    int py = y + 2 + row * 9;
    vga_text(x + 3, py, PROMPT, C_LGREEN);
    vga_text(x + 3 + 8 * 5, py, input, C_WHITE);
    vga_rect(x + 3 + 8 * (5 + ilen), py + 7, 8, 2, C_LGREEN);       /* cursor */
}

const App terminal_app = { "Terminal", 280, 150, term_init, term_draw, term_key, 0, 0 };
