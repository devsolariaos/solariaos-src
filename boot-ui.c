/* boot-ui.c - SolariaOS boot manager, boot animation and kernel panic.
 *   - reads config/solaria.cfg (embedded as bootcfg_text) : cfg_get / cfg_int
 *   - GRUB-style boot menu with countdown (keyboard or mouse)
 *   - sunrise boot animation with a log
 *   - random kernel panic at boot ("panic_chance" in the cfg); type "reboot" to restart
 */
#include "solaria.h"

/* ===================================================================== */
/*  Configuration                                                         */
/* ===================================================================== */
static char valbuf[64];

const char *cfg_get(const char *key, const char *def)
{
    const char *p = bootcfg_text;
    int klen = k_strlen(key);
    while (*p) {
        const char *le = p;
        while (*le && *le != '\n') le++;
        const char *s = p;
        while (s < le && (*s == ' ' || *s == '\t')) s++;
        if (s < le && *s != '#') {
            const char *eq = s;
            while (eq < le && *eq != '=') eq++;
            if (eq < le) {
                const char *ke = eq;
                while (ke > s && (ke[-1] == ' ' || ke[-1] == '\t')) ke--;
                int match = ((int)(ke - s) == klen);
                for (int i = 0; match && i < klen; i++)
                    if (s[i] != key[i]) match = 0;
                if (match) {
                    const char *vs = eq + 1, *ve;
                    while (vs < le && (*vs == ' ' || *vs == '\t')) vs++;
                    ve = vs;
                    while (ve < le && *ve != '#') ve++;
                    while (ve > vs && (ve[-1] == ' ' || ve[-1] == '\t' || ve[-1] == '\r')) ve--;
                    int n = (int)(ve - vs);
                    if (n > 63) n = 63;
                    for (int i = 0; i < n; i++) valbuf[i] = vs[i];
                    valbuf[n] = 0;
                    return valbuf;
                }
            }
        }
        p = le;
        if (*p == '\n') p++;
    }
    return def;
}

int cfg_int(const char *key, int def)
{
    const char *s = cfg_get(key, 0);
    if (!s || !*s) return def;
    int neg = 0, v = 0;
    if (*s == '-') { neg = 1; s++; }
    while (*s >= '0' && *s <= '9') v = v * 10 + (*s++ - '0');
    return neg ? -v : v;
}

/* ===================================================================== */
/*  Random numbers                                                        */
/* ===================================================================== */
static u32 rng = 1;

static u32 rnd(void)
{
    rng ^= rng << 13;
    rng ^= rng >> 17;
    rng ^= rng << 5;
    return rng;
}

static void hex8(u32 v, char *out)
{
    for (int i = 7; i >= 0; i--) { out[i] = "0123456789ABCDEF"[v & 15]; v >>= 4; }
    out[8] = 0;
}

/* ===================================================================== */
/*  Kernel panic                                                          */
/* ===================================================================== */
static void panic_line(int *y, const char *a, u8 color)
{
    vga_text(2, *y, a, color);
    *y += 9;
}

static void panic_draw(const char *reason, const u32 *reg, const char *input, int ilen,
                       const char *note)
{
    char h[9], line[48];
    int y = 4, p;

    vga_clear(C_BLACK);
    panic_line(&y, "Kernel panic - not syncing:", C_WHITE);
    panic_line(&y, reason, C_LRED);
    panic_line(&y, "CPU: 0 PID: 1 Comm: init Not tainted", C_LGRAY);

    hex8(reg[0], h);
    p = 0; for (const char *t = "EIP: 0008:"; *t;) line[p++] = *t++;
    for (int i = 0; h[i];) line[p++] = h[i++];
    for (const char *t = "  EFLAGS: 00010246"; *t;) line[p++] = *t++;
    line[p] = 0; panic_line(&y, line, C_LGRAY);

    static const char *names[6] = { "EAX", "EBX", "ECX", "EDX", "ESI", "EDI" };
    for (int r = 0; r < 6; r += 2) {
        p = 0;
        for (int k = 0; k < 2; k++) {
            for (const char *t = names[r + k]; *t;) line[p++] = *t++;
            line[p++] = ':'; line[p++] = ' ';
            hex8(reg[1 + r + k], h);
            for (int i = 0; h[i];) line[p++] = h[i++];
            line[p++] = ' '; line[p++] = ' ';
        }
        line[p] = 0; panic_line(&y, line, C_LGRAY);
    }
    panic_line(&y, "Call Trace:", C_LGRAY);
    hex8(reg[7], h);
    p = 0; for (const char *t = " [<"; *t;) line[p++] = *t++;
    for (int i = 0; h[i];) line[p++] = h[i++];
    for (const char *t = ">] wm_open+0x1c/0x40"; *t;) line[p++] = *t++;
    line[p] = 0; panic_line(&y, line, C_LGRAY);
    hex8(reg[8], h);
    p = 0; for (const char *t = " [<"; *t;) line[p++] = *t++;
    for (int i = 0; h[i];) line[p++] = h[i++];
    for (const char *t = ">] kernel_main+0x9a/0x200"; *t;) line[p++] = *t++;
    line[p] = 0; panic_line(&y, line, C_LGRAY);
    panic_line(&y, "---[ end Kernel panic ]---", C_WHITE);
    y += 5;
    panic_line(&y, "Type 'reboot' and press Enter.", C_YELLOW);
    if (note[0]) panic_line(&y, note, C_LRED);
    vga_text(2, y, "panic# ", C_LGREEN);
    vga_text(2 + 56, y, input, C_WHITE);
    vga_rect(2 + 56 + ilen * 8, y + 7, 8, 2, C_LGREEN);
    vga_flip();
}

void kernel_panic(const char *reason)
{
    u32 reg[9];
    reg[0] = 0x00010000u + (rnd() & 0xFFFFu);
    for (int i = 1; i < 7; i++) reg[i] = rnd();
    reg[7] = 0x00010000u + (rnd() & 0xFFFFu);
    reg[8] = 0x00010000u + (rnd() & 0xFFFFu);

    char input[16];
    int ilen = 0, redraw = 1;
    const char *note = "";
    input[0] = 0;

    vga_reset_clip();
    for (;;) {
        drivers_poll();
        int k;
        while ((k = key_get()) >= 0) {
            redraw = 1;
            if (k == 8) { if (ilen > 0) input[--ilen] = 0; }
            else if (k == '\n') {
                if (!k_strcmp(input, "reboot")) system_reboot();
                note = !k_strcmp(input, "help") ? "Commands: reboot" : "Unknown command.";
                ilen = 0; input[0] = 0;
            } else if (k >= 32 && k < 127 && ilen < 15) {
                input[ilen++] = (char)k;
                input[ilen] = 0;
            }
        }
        if (redraw) { redraw = 0; panic_draw(reason, reg, input, ilen, note); }
        asm volatile("pause");
    }
}

/* ===================================================================== */
/*  Boot menu                                                             */
/* ===================================================================== */
#define MENU_ENTRIES 3
static const char *entries[MENU_ENTRIES] = { "SolariaOS", "SolariaOS (safe mode)", "Restart" };

static void menu_draw(const char *title, int sel, int counting, int remaining)
{
    vga_clear(C_TASKBAR);
    vga_disc(160, 20, 8, C_ACCENT);
    vga_disc(160, 20, 5, C_YELLOW);
    vga_text((SCREEN_W - 8 * k_strlen(title)) / 2, 34, title, C_WHITE);
    vga_frame(30, 50, 260, MENU_ENTRIES * 16 + 6, C_LGRAY);
    for (int i = 0; i < MENU_ENTRIES; i++) {
        int y = 54 + i * 16;
        if (i == sel) vga_rect(32, y - 1, 256, 14, C_LGRAY);
        vga_text(40, y + 2, entries[i], i == sel ? C_BLACK : C_LGRAY);
    }
    vga_text(24, 118, "Use the UP and DOWN keys to select.", C_LGRAY);
    vga_text(24, 130, "ENTER boots, or click an entry.", C_LGRAY);
    if (counting) {
        char n[12], line[40];
        k_itoa(remaining, n);
        int p = 0;
        for (const char *t = "Booting in "; *t;) line[p++] = *t++;
        for (int i = 0; n[i];) line[p++] = n[i++];
        for (const char *t = "s... (any key stops)"; *t;) line[p++] = *t++;
        line[p] = 0;
        vga_text(24, 158, line, C_YELLOW);
    } else {
        vga_text(24, 158, "Autoboot stopped.", C_DGRAY);
    }
    vga_rect(mouse.x, mouse.y, 1, 9, C_WHITE);                  /* small pointer */
    for (int i = 0; i < 5; i++) vga_pixel(mouse.x + i, mouse.y + i, C_WHITE);
    vga_flip();
}

static int boot_menu(void)
{
    char title_copy[40];                        /* cfg_get uses one shared buffer: copy first */
    k_strncpy(title_copy, cfg_get("menu_title", "SolariaOS Boot Manager"), 40);
    int timeout = cfg_int("timeout", 5);
    int sel = cfg_int("default", 0);
    if (sel < 0 || sel > 1) sel = 0;
    if (timeout <= 0) return sel;

    u32 start = uptime_ms();
    int counting = 1, last_remaining = -1, redraw = 1;
    int old_mx = mouse.x, old_my = mouse.y, old_btn = 0;

    for (;;) {
        drivers_poll();
        u32 now = uptime_ms();

        int k;
        while ((k = key_get()) >= 0) {
            counting = 0; redraw = 1;
            if (k == KEY_UP && sel > 0) sel--;
            else if (k == KEY_DOWN && sel < MENU_ENTRIES - 1) sel++;
            else if (k == '\n') goto chosen;
        }

        if (mouse.x != old_mx || mouse.y != old_my) {
            old_mx = mouse.x; old_my = mouse.y;
            counting = 0; redraw = 1;
            for (int i = 0; i < MENU_ENTRIES; i++)
                if (IN_RECT(mouse.x, mouse.y, 32, 53 + i * 16, 256, 14)) sel = i;
        }
        if ((mouse.buttons & 1) && !(old_btn & 1)) {
            for (int i = 0; i < MENU_ENTRIES; i++)
                if (IN_RECT(mouse.x, mouse.y, 32, 53 + i * 16, 256, 14)) { sel = i; goto chosen; }
        }
        old_btn = mouse.buttons;

        int remaining = timeout - (int)((now - start) / 1000);
        if (counting && remaining <= 0) goto chosen;
        if (counting && remaining != last_remaining) { last_remaining = remaining; redraw = 1; }

        if (redraw) { redraw = 0; menu_draw(title_copy, sel, counting, remaining); }
        asm volatile("pause");
    }
chosen:
    if (sel == 2) system_reboot();
    return sel;
}

/* ===================================================================== */
/*  Boot animation                                                        */
/* ===================================================================== */
static const char *steps[5] = {
    "Kernel loaded", "VGA 320x200 graphics", "PS/2 keyboard and mouse",
    "RAM file system", "Window manager"
};
static const char *reasons[3] = {
    "i8042: PS/2 controller timeout",
    "VFS: Unable to mount root fs",
    "wm: NULL pointer dereference"
};

static void animate(int panic_step)             /* panic_step: 2..4, or -1 for none */
{
    const u32 T = 3600;
    u32 t0 = uptime_ms(), last = 0, fail_at = 0;
    int fail_p = 0;

    for (;;) {
        drivers_poll();
        u32 now = uptime_ms();
        u32 el = now - t0;

        int skip = (mouse.buttons & 1) != 0;
        int k;
        while ((k = key_get()) >= 0) skip = 1;
        if (skip && panic_step < 0) return;

        if (now - last < 30) { asm volatile("pause"); continue; }
        last = now;

        int shown = el < 300 ? 0 : (int)((el - 300) / 650) + 1;
        if (shown > 5) shown = 5;
        int p = (int)(el * 1000 / T);
        if (p > 1000) p = 1000;

        int failing = 0;
        if (panic_step >= 0 && shown > panic_step) {
            failing = 1;
            shown = panic_step + 1;
            if (!fail_at) { fail_at = now; fail_p = p; }
            p = fail_p;
        }

        vga_clear(C_BLACK);
        int cy = 135 - (65 * p) / 1000;
        vga_disc(160, cy, 34, C_BROWN);
        vga_disc(160, cy, 28, C_ACCENT);
        vga_disc(160, cy, 20, C_YELLOW);
        vga_rect(0, 112, SCREEN_W, SCREEN_H - 112, C_BLACK);
        vga_hline(0, 112, SCREEN_W, C_ACCENT);
        if (p > 200) vga_text_scaled(52, 8, "SolariaOS", C_WHITE, 3);

        for (int i = 0; i < shown; i++) {
            int bad = failing && i == panic_step;
            vga_text(40, 118 + i * 10, bad ? "[FAIL]" : "[ OK ]", bad ? C_LRED : C_LGREEN);
            vga_text(100, 118 + i * 10, steps[i], C_WHITE);
        }
        vga_frame(60, 182, 200, 8, C_LGRAY);
        vga_rect(62, 184, 196 * p / 1000, 4, failing ? C_RED : C_ACCENT);
        vga_flip();

        if (failing && now - fail_at > 800) kernel_panic(reasons[panic_step - 2]);
        if (!failing && el >= T + 300) return;
    }
}

/* ===================================================================== */
/*  Entry: returns 1 when safe mode was selected                          */
/* ===================================================================== */
int boot_sequence(void)
{
    rng = entropy() | 1;
    for (int i = 0; i < 8; i++) rnd();

    int sel = boot_menu();
    if (sel == 1) return 1;                     /* safe mode: no animation, no panic */

    int chance = cfg_int("panic_chance", 20);
    int will_panic = (int)(rnd() % 100) < chance;
    int step = 2 + (int)(rnd() % 3);

    if (!k_strcmp(cfg_get("animation", "on"), "on"))
        animate(will_panic ? step : -1);
    else if (will_panic)
        kernel_panic(reasons[step - 2]);
    return 0;
}
