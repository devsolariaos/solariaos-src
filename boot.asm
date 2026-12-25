# =====================================================================
#  SolariaOS - boot sector (512 bytes)
#
#  Written in GNU assembler syntax (Intel flavour) so that the whole
#  system builds with plain binutils:
#      as --32 --defsym KERNEL_SECTORS=<n> boot.asm
#
#  What it does:
#    1. loads the kernel (sectors 1..N) to 0x10000
#       - tries BIOS LBA reads first, falls back to CHS reads
#    2. switches the screen to VGA mode 13h (320x200, 256 colours)
#    3. enables the A20 line
#    4. enters 32-bit protected mode and jumps to the kernel
# =====================================================================
.intel_syntax noprefix
.code16
.section .text
.global _start

_start:
    cli
    xor ax, ax
    mov ds, ax
    mov es, ax
    mov ss, ax
    mov sp, 0x7C00
    sti
    cld
    mov BYTE PTR [boot_drive], dl

    mov si, offset msg_boot
    call print

    # ---- ask the BIOS for the drive geometry (used by the CHS fallback) ----
    mov WORD PTR [spt], 18
    mov WORD PTR [heads], 2
    mov ah, 0x08
    mov dl, BYTE PTR [boot_drive]
    xor di, di
    int 0x13
    jc 1f
    mov al, cl
    and ax, 0x003F
    jz 1f
    mov WORD PTR [spt], ax
    mov al, dh
    xor ah, ah
    inc ax
    mov WORD PTR [heads], ax
1:
    xor ax, ax
    mov es, ax

    # ---- load the kernel: sector 1.. -> 0x1000:0000 ----
    mov WORD PTR [lba], 1
    mov WORD PTR [segm], 0x1000
    mov cx, offset KERNEL_SECTORS
load_loop:
    push cx
    call read_sector
    pop cx
    jc disk_error
    inc WORD PTR [lba]
    add WORD PTR [segm], 0x20
    loop load_loop

    # ---- VGA mode 13h ----
    mov ax, 0x0013
    int 0x10

    # ---- A20 line ----
    mov ax, 0x2401
    int 0x15
    in al, 0x92
    or al, 2
    and al, 0xFE
    out 0x92, al

    # ---- protected mode ----
    cli
    lgdt [gdt_descriptor]
    mov eax, cr0
    or eax, 1
    mov cr0, eax
    .byte 0x66, 0xEA            # far jmp 0x08:pm_entry (32-bit offset)
    .long pm_entry
    .word 0x08

# ---------------------------------------------------------------------
# read_sector: reads LBA [lba] to [segm]:0000. CF set on failure.
# ---------------------------------------------------------------------
read_sector:
    mov di, 3
.Lretry:
    cmp BYTE PTR [use_chs], 0
    jne .Lchs
    mov ax, WORD PTR [segm]
    mov WORD PTR [dap_seg], ax
    mov ax, WORD PTR [lba]
    mov WORD PTR [dap_lba], ax
    mov si, offset dap
    mov dl, BYTE PTR [boot_drive]
    mov ah, 0x42
    int 0x13
    jnc .Lok
    mov BYTE PTR [use_chs], 1   # LBA not supported: use CHS from now on
    jmp .Lretry
.Lchs:
    mov ax, WORD PTR [lba]
    xor dx, dx
    div WORD PTR [spt]          # ax = lba / spt, dx = lba % spt
    inc dl
    mov cl, dl                  # sector (1-based)
    xor dx, dx
    div WORD PTR [heads]        # ax = cylinder, dx = head
    mov ch, al
    shl ah, 6
    or cl, ah
    mov dh, dl
    mov dl, BYTE PTR [boot_drive]
    mov bx, WORD PTR [segm]
    mov es, bx
    xor bx, bx
    mov ax, 0x0201
    int 0x13
    jnc .Lok
    mov dl, BYTE PTR [boot_drive]
    xor ax, ax
    int 0x13                    # reset disk, then retry
    dec di
    jnz .Lretry
    stc
    ret
.Lok:
    clc
    ret

disk_error:
    mov si, offset msg_err
    call print
.Lhang:
    hlt
    jmp .Lhang

print:
    lodsb
    or al, al
    jz .Ldone
    mov ah, 0x0E
    mov bx, 0x0007
    int 0x10
    jmp print
.Ldone:
    ret

# ---------------------------------------------------------------------
# 32-bit entry point
# ---------------------------------------------------------------------
.code32
pm_entry:
    mov ax, 0x10
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax
    mov ss, ax
    mov esp, 0x90000
    mov eax, 0x10000
    call eax
.Lhalt32:
    hlt
    jmp .Lhalt32

# ---------------------------------------------------------------------
# data
# ---------------------------------------------------------------------
.align 4
gdt:
    .quad 0x0000000000000000
    .quad 0x00CF9A000000FFFF    # 0x08: 32-bit code, base 0, 4 GB
    .quad 0x00CF92000000FFFF    # 0x10: 32-bit data, base 0, 4 GB
gdt_end:
gdt_descriptor:
    .word gdt_end - gdt - 1
    .long gdt

boot_drive: .byte 0
use_chs:    .byte 0
spt:        .word 18
heads:      .word 2
lba:        .word 0
segm:       .word 0
.align 4
dap:
    .byte 0x10, 0
    .word 1
    .word 0
dap_seg:    .word 0
dap_lba:    .long 0
            .long 0

msg_boot:   .asciz "SolariaOS: loading kernel...\r\n"
msg_err:    .asciz "Disk read error!\r\n"

.org 510
.word 0xAA55
