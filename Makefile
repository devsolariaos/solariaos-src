# SolariaOS Makefile
# Needs: gcc/g++ with 32-bit support (gcc-multilib), binutils (as, ld, objcopy), make.
#
#   make        builds SolariaOS.img
#   make run    starts it in QEMU (if installed)
#   make clean

CC      = gcc
CXX     = g++
AS      = as
LD      = ld
OBJCOPY = objcopy

COMMON   = -m32 -march=i386 -O2 -Wall -Wextra -Wno-unused-parameter \
           -ffreestanding -fno-pic -fno-pie -fno-stack-protector \
           -fno-asynchronous-unwind-tables -fno-tree-loop-distribute-patterns \
           -mno-sse -mno-mmx -nostdlib
CFLAGS   = $(COMMON)
CXXFLAGS = $(COMMON) -fno-exceptions -fno-rtti -fno-threadsafe-statics -fno-use-cxa-atexit

OBJS = kernel.o vga.o drivers.o notes-app.o files-app.o paint-app.o

all: SolariaOS.img

%.o: %.c solaria.h
	$(CC) $(CFLAGS) -c $< -o $@

%.o: %.cpp solaria.h
	$(CXX) $(CXXFLAGS) -c $< -o $@

kernel.elf: $(OBJS) linker.ld
	$(LD) -m elf_i386 -T linker.ld -o $@ $(OBJS)

kernel.bin: kernel.elf
	$(OBJCOPY) -O binary $< $@

# The boot sector needs to know how many sectors the kernel occupies.
boot.bin: boot.asm kernel.bin
	SECT=$$(( ($$(stat -c %s kernel.bin) + 511) / 512 )); \
	$(AS) --32 --defsym KERNEL_SECTORS=$$SECT -o boot.o boot.asm && \
	$(LD) -m elf_i386 -Ttext 0x7C00 --oformat binary -o boot.bin boot.o

# Boot sector + kernel, padded to a 1.44 MB disk image
SolariaOS.img: boot.bin kernel.bin
	cat boot.bin kernel.bin > $@
	truncate -s 1474560 $@

run: SolariaOS.img
	qemu-system-i386 -drive format=raw,file=SolariaOS.img -m 64

clean:
	rm -f *.o *.elf *.bin SolariaOS.img

.PHONY: all run clean
