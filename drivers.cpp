// drivers.cpp - SolariaOS hardware drivers (polled, no interrupts):
//   PS/2 keyboard + PS/2 mouse, CMOS real-time clock, reboot / shutdown.
#include "solaria.h"

extern "C" {

MouseState mouse;

// ---------------------------------------------------------------- port I/O
u8 inb(u16 port) {
    u8 v;
    asm volatile("inb %1, %0" : "=a"(v) : "Nd"(port));
    return v;
}
void outb(u16 port, u8 v) { asm volatile("outb %0, %1" : : "a"(v), "Nd"(port)); }
u16 inw(u16 port) {
    u16 v;
    asm volatile("inw %1, %0" : "=a"(v) : "Nd"(port));
    return v;
}
void outw(u16 port, u16 v) { asm volatile("outw %0, %1" : : "a"(v), "Nd"(port)); }

// -------------------------------------------------------- keyboard (set 1)
static const char map_normal[] =
    "\0\033" "1234567890-=\b\t" "qwertyuiop[]\n\0" "asdfghjkl;'`\0\\"
    "zxcvbnm,./\0*\0 ";
static const char map_shift[] =
    "\0\033" "!@#$%^&*()_+\b\t" "QWERTYUIOP{}\n\0" "ASDFGHJKL:\"~\0|"
    "ZXCVBNM<>?\0*\0 ";
static_assert(sizeof(map_normal) == 59, "normal key map must have 58 entries");
static_assert(sizeof(map_shift) == 59, "shift key map must have 58 entries");

static int shift_down, caps_on, e0_prefix;
static int keyq[32];
static int kq_head, kq_tail;

static void key_push(int k) {
    int n = (kq_head + 1) & 31;
    if (n == kq_tail) return;
    keyq[kq_head] = k;
    kq_head = n;
}

int key_get(void) {
    if (kq_head == kq_tail) return -1;
    int k = keyq[kq_tail];
    kq_tail = (kq_tail + 1) & 31;
    return k;
}

static void key_byte(u8 sc) {
    if (sc == 0xE0) { e0_prefix = 1; return; }
    if (sc == 0xE1) return;                       // Pause key: ignore
    int release = sc & 0x80;
    u8 code = sc & 0x7F;
    int ext = e0_prefix;
    e0_prefix = 0;

    if (code == 0x2A || code == 0x36) {           // left / right shift
        if (!ext) shift_down = !release;
        return;
    }
    if (release) return;

    if (ext) {
        switch (code) {
        case 0x48: key_push(KEY_UP);    break;
        case 0x50: key_push(KEY_DOWN);  break;
        case 0x4B: key_push(KEY_LEFT);  break;
        case 0x4D: key_push(KEY_RIGHT); break;
        case 0x53: key_push(KEY_DEL);   break;
        case 0x47: key_push(KEY_HOME);  break;
        case 0x4F: key_push(KEY_END);   break;
        case 0x1C: key_push('\n');      break;    // keypad enter
        }
        return;
    }
    if (code == 0x3A) { caps_on = !caps_on; return; }
    if (code >= 0x3B && code <= 0x41) { key_push(KEY_F1 + (code - 0x3B)); return; }
    if (code < 58) {
        char c = shift_down ? map_shift[code] : map_normal[code];
        if (!c) return;
        if (caps_on) {
            if (c >= 'a' && c <= 'z') c -= 32;
            else if (c >= 'A' && c <= 'Z') c += 32;
        }
        key_push((unsigned char)c);
    }
}

// ------------------------------------------------------------ PS/2 mouse
static u8 m_buf[3];
static int m_idx;

static void mouse_byte(u8 d) {
    if (m_idx == 0 && !(d & 0x08)) return;        // out of sync: wait for a first byte
    m_buf[m_idx++] = d;
    if (m_idx < 3) return;
    m_idx = 0;
    if (m_buf[0] & 0xC0) return;                  // overflow: drop packet
    int dx = m_buf[1];
    int dy = m_buf[2];
    if (m_buf[0] & 0x10) dx -= 256;
    if (m_buf[0] & 0x20) dy -= 256;
    mouse.x += dx;
    mouse.y -= dy;
    if (mouse.x < 0) mouse.x = 0;
    if (mouse.y < 0) mouse.y = 0;
    if (mouse.x > SCREEN_W - 1) mouse.x = SCREEN_W - 1;
    if (mouse.y > SCREEN_H - 1) mouse.y = SCREEN_H - 1;
    mouse.buttons = m_buf[0] & 7;
}

// ---------------------------------------------------------- 8042 controller
static void kbc_wait_write(void) {
    for (int t = 0; t < 100000 && (inb(0x64) & 2); t++) { }
}
static void kbc_wait_read(void) {
    for (int t = 0; t < 100000 && !(inb(0x64) & 1); t++) { }
}
static void mouse_write(u8 v) {
    kbc_wait_write(); outb(0x64, 0xD4);
    kbc_wait_write(); outb(0x60, v);
    kbc_wait_read();  inb(0x60);                  // ACK
}

void drivers_init(void) {
    mouse.x = SCREEN_W / 2;
    mouse.y = SCREEN_H / 2;
    mouse.buttons = 0;

    for (int t = 0; t < 64 && (inb(0x64) & 1); t++) inb(0x60);   // flush

    kbc_wait_write(); outb(0x64, 0xA8);           // enable mouse port
    kbc_wait_write(); outb(0x64, 0x20);           // read config byte
    kbc_wait_read();
    u8 cfg = inb(0x60);
    cfg &= (u8)~0x33;                             // no IRQs, clocks on
    kbc_wait_write(); outb(0x64, 0x60);
    kbc_wait_write(); outb(0x60, cfg);

    mouse_write(0xF6);                            // defaults
    mouse_write(0xF4);                            // enable streaming

    outb(0x43, 0x34);                             // PIT channel 0: mode 2, 16-bit, free running
    outb(0x40, 0);
    outb(0x40, 0);
}

void drivers_poll(void) {
    for (int n = 0; n < 64; n++) {
        u8 st = inb(0x64);
        if (!(st & 1)) break;
        u8 d = inb(0x60);
        if (st & 0x20) mouse_byte(d);
        else           key_byte(d);
    }
}

// --------------------------------------------------------------- CMOS clock
static u8 cmos(u8 reg) {
    outb(0x70, reg);
    return inb(0x71);
}

static int bcd(int v) { return (v & 15) + (v >> 4) * 10; }

void rtc_get(int *h, int *m, int *s) {
    for (int t = 0; t < 10000 && (cmos(0x0A) & 0x80); t++) { }
    int sec = cmos(0x00), min = cmos(0x02), hr = cmos(0x04);
    int b = cmos(0x0B);
    int pm = hr & 0x80;
    hr &= 0x7F;
    if (!(b & 4)) { sec = bcd(sec); min = bcd(min); hr = bcd(hr); }
    if (!(b & 2)) { hr %= 12; if (pm) hr += 12; }
    *h = hr % 24; *m = min % 60; *s = sec % 60;
}

// ------------------------------------------------- uptime from PIT channel 0
// The counter counts down at 1.193182 MHz and wraps every ~55 ms, so this must be
// called regularly (the main loop does). Used for game timing.
u32 uptime_ms(void) {
    static u32 prev, pulses, ms;
    static int first = 1;
    outb(0x43, 0x00);                             // latch counter
    u32 now = inb(0x40);
    now |= (u32)inb(0x40) << 8;
    if (first) { prev = now; first = 0; }
    pulses += (prev - now) & 0xFFFF;
    prev = now;
    ms += pulses / 1193;
    pulses %= 1193;
    return ms;
}

// Cheap random seed: PIT counter mixed with the RTC time.
u32 entropy(void) {
    outb(0x43, 0x00);
    u32 v = inb(0x40);
    v |= (u32)inb(0x40) << 8;
    int h, m, s;
    rtc_get(&h, &m, &s);
    return (v * 2654435761u) ^ ((u32)(h * 3600 + m * 60 + s) * 40503u) ^ (v << 16);
}

// -------------------------------------------------------------------- power
void system_reboot(void) {
    kbc_wait_write();
    outb(0x64, 0xFE);                             // pulse the CPU reset line
    for (;;) asm volatile("cli; hlt");
}

void system_shutdown(void) {
    outw(0x604, 0x2000);                          // QEMU / Limbo ACPI
    outw(0xB004, 0x2000);                         // older QEMU / Bochs
    outw(0x4004, 0x3400);                         // VirtualBox
    for (;;) asm volatile("cli; hlt");
}

} // extern "C"
