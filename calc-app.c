/* calc-app.c - SolariaOS calculator (integers). Mouse or keyboard:
 * 0-9, + - * /, Enter or = for the result, Backspace, C to clear.
 */
#include "solaria.h"

static int acc, cur, disp, op, fresh, err;

static const char *labels[4][4] = {
    { "C", "<", "+/-", "/" },
    { "7", "8", "9", "*" },
    { "4", "5", "6", "-" },
    { "1", "2", "3", "+" }
};
static const char codes[4][4] = {
    { 'C', '<', 'N', '/' },
    { '7', '8', '9', '*' },
    { '4', '5', '6', '-' },
    { '1', '2', '3', '+' }
};

#define BX(c)  (3 + (c) * 37)
#define BY(r)  (30 + (r) * 21)

static void calc_init(void)
{
    acc = cur = disp = op = err = 0;
    fresh = 1;
}

static int apply(int a, int o, int b)
{
    switch (o) {
    case '+': return a + b;
    case '-': return a - b;
    case '*': return a * b;
    case '/': if (b == 0) { err = 1; return 0; } return a / b;
    }
    return b;
}

static void press(int code)
{
    if (err && code != 'C') return;
    if (code >= '0' && code <= '9') {
        int d = code - '0';
        if (fresh) { cur = 0; fresh = 0; }
        if (cur > -100000000 && cur < 100000000) cur = cur < 0 ? cur * 10 - d : cur * 10 + d;
        disp = cur;
    } else if (code == 'C') {
        calc_init();
    } else if (code == '<') {
        if (!fresh) { cur /= 10; disp = cur; }
    } else if (code == 'N') {
        cur = -cur; disp = cur; fresh = 0;
    } else if (code == '+' || code == '-' || code == '*' || code == '/') {
        if (op && !fresh) acc = apply(acc, op, cur); else acc = cur;
        op = code; fresh = 1; disp = acc;
    } else if (code == '=') {
        if (op) { acc = apply(acc, op, cur); cur = acc; disp = acc; op = 0; fresh = 1; }
    }
}

static void calc_draw(int x, int y, int w, int h)
{
    (void)w; (void)h;
    vga_rect(x + 3, y + 3, 145, 22, C_WHITE);
    vga_frame(x + 3, y + 3, 145, 22, C_DGRAY);
    char s[16];
    if (err) k_strncpy(s, "Error", 16); else k_itoa(disp, s);
    int n = k_strlen(s), scale = n <= 8 ? 2 : 1;
    vga_text_scaled(x + 145 - n * 8 * scale, y + 5 + (scale == 2 ? 3 : 8), s, C_TEXT, scale);

    for (int r = 0; r < 4; r++)
        for (int c = 0; c < 4; c++)
            ui_button(x + BX(c), y + BY(r), 34, 18, labels[r][c],
                      op && fresh && codes[r][c] == op);
    ui_button(x + BX(0), y + BY(4), 71, 18, "0", 0);
    ui_button(x + BX(2), y + BY(4), 71, 18, "=", 0);
}

static void calc_key(int k)
{
    if (k == '\n') k = '=';
    else if (k == 8) k = '<';
    else if (k == 'c') k = 'C';
    if ((k >= '0' && k <= '9') || k == '+' || k == '-' || k == '*' || k == '/' ||
        k == '=' || k == '<' || k == 'C')
        press(k);
}

static void calc_mouse(int rx, int ry, int down, int pressed)
{
    (void)down;
    if (!pressed) return;
    for (int r = 0; r < 4; r++)
        for (int c = 0; c < 4; c++)
            if (IN_RECT(rx, ry, BX(c), BY(r), 34, 18)) { press(codes[r][c]); return; }
    if (IN_RECT(rx, ry, BX(0), BY(4), 71, 18)) press('0');
    else if (IN_RECT(rx, ry, BX(2), BY(4), 71, 18)) press('=');
}

const App calc_app = { "Calc", 153, 153, calc_init, calc_draw, calc_key, calc_mouse, 0 };
