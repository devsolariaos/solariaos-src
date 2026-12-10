#include <stdint.h>
#include <stddef.h>

#define VGA_MEMORY      ((volatile uint16_t *)0xB8000)
#define VGA_WIDTH       80
#define VGA_HEIGHT      25

#define COM1_PORT       0x3F8
#define PS2_DATA_PORT   0x60
#define PS2_STATUS_PORT 0x64
#define PIT_CMD_PORT    0x43
#define PIT_CH0_PORT    0x40

typedef struct __attribute__((packed)) {
    uint16_t limit;
    uint32_t base;
} gdt_ptr_t;

static uint16_t vga_cursor = 0;
static volatile uint32_t pit_ticks = 0;

/* --- Temel x86 Port ve CPU Yardımcıları --- */

static inline void outb(uint16_t port, uint8_t val) {
    __asm__ volatile ("outb %0, %1" : : "a"(val), "Nd"(port));
}

static inline uint8_t inb(uint16_t port) {
    uint8_t ret;
    __asm__ volatile ("inb %1, %0" : "=a"(ret) : "Nd"(port));
    return ret;
}

static inline void io_wait(void) {
    outb(0x80, 0x00);
}

void x86_cli(void) {
    __asm__ volatile ("cli");
}

void x86_sti(void) {
    __asm__ volatile ("sti");
}

void x86_hlt(void) {
    __asm__ volatile ("hlt");
}

void x86_lgdt(uint32_t base, uint16_t limit) {
    gdt_ptr_t ptr;
    ptr.limit = limit;
    ptr.base = base;
    __asm__ volatile ("lgdt %0" : : "m"(ptr));
}

/* --- VGA Metin Modu Sürücüsü --- */

void vga_clear(uint8_t color) {
    uint16_t blank = ((uint16_t)color << 8) | ' ';
    for (uint16_t i = 0; i < VGA_WIDTH * VGA_HEIGHT; i++) {
        VGA_MEMORY[i] = blank;
    }
    vga_cursor = 0;
}

static void vga_scroll_if_needed(uint8_t color) {
    if (vga_cursor < VGA_WIDTH * VGA_HEIGHT) {
        return;
    }
    uint16_t blank = ((uint16_t)color << 8) | ' ';
    for (uint16_t i = 0; i < (VGA_HEIGHT - 1) * VGA_WIDTH; i++) {
        VGA_MEMORY[i] = VGA_MEMORY[i + VGA_WIDTH];
    }
    for (uint16_t i = (VGA_HEIGHT - 1) * VGA_WIDTH; i < VGA_WIDTH * VGA_HEIGHT; i++) {
        VGA_MEMORY[i] = blank;
    }
    vga_cursor = (VGA_HEIGHT - 1) * VGA_WIDTH;
}

void vga_putc(char c, uint8_t color) {
    if (c == '\n') {
        vga_cursor = (vga_cursor / VGA_WIDTH + 1) * VGA_WIDTH;
    } else if (c == '\r') {
        vga_cursor = (vga_cursor / VGA_WIDTH) * VGA_WIDTH;
    } else if (c == '\b') {
        if (vga_cursor > 0) {
            vga_cursor--;
            VGA_MEMORY[vga_cursor] = ((uint16_t)color << 8) | ' ';
        }
    } else {
        VGA_MEMORY[vga_cursor++] = ((uint16_t)color << 8) | (uint8_t)c;
    }
    vga_scroll_if_needed(color);
}

void vga_print(const char *str, uint8_t color) {
    while (*str) {
        vga_putc(*str++, color);
    }
}

/* --- UART / Seri Port (COM1) Sürücüsü --- */

void serial_init(uint16_t port) {
    outb(port + 1, 0x00);
    outb(port + 3, 0x80);
    outb(port + 0, 0x03); /* 38400 baud */
    outb(port + 1, 0x00);
    outb(port + 3, 0x03); /* 8N1 */
    outb(port + 2, 0xC7);
    outb(port + 4, 0x0B);
}

void serial_putc(uint16_t port, char c) {
    while ((inb(port + 5) & 0x20) == 0) {
        io_wait();
    }
    outb(port, (uint8_t)c);
}

void serial_print(uint16_t port, const char *str) {
    while (*str) {
        if (*str == '\n') {
            serial_putc(port, '\r');
        }
        serial_putc(port, *str++);
    }
}

/* --- PIT (8253/8254) Zamanlayıcı --- */

void pit_init(uint32_t frequency_hz) {
    if (frequency_hz == 0) {
        return;
    }
    uint16_t divisor = (uint16_t)(1193182U / frequency_hz);
    outb(PIT_CMD_PORT, 0x36); /* Kanal 0, lobyte/hibyte, kare dalga */
    outb(PIT_CH0_PORT, (uint8_t)(divisor & 0xFF));
    outb(PIT_CH0_PORT, (uint8_t)((divisor >> 8) & 0xFF));
}

void pit_on_tick(void) {
    pit_ticks++;
}

uint32_t pit_get_ticks(void) {
    return pit_ticks;
}

int keyboard_has_scancode(void) {
    return (inb(PS2_STATUS_PORT) & 0x01) != 0;
}

uint8_t keyboard_read_scancode(void) {
    while (!keyboard_has_scancode()) {
        io_wait();
    }
    return inb(PS2_DATA_PORT);
}
