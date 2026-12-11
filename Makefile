# SolariaOS Makefile
# Needs: gcc/g++ with 32-bit support (gcc-multilib), binutils (as, ld, objcopy), make.
#
#   make        builds Build/SolariaOS.img (and boot.o, kernel.elf, ... in Build/)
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

BUILD = Build
OBJS  = $(addprefix $(BUILD)/, kernel.o vga.o drivers.o notes-app.o files-app.o \
        paint-app.o terminal-app.o calc-app.o game-app.o settings-app.o wallpaper.o)

all: $(BUILD)/SolariaOS.img
	cp $(BUILD)/SolariaOS.img SolariaOS.img

$(BUILD):
	mkdir -p $(BUILD)

$(BUILD)/%.o: %.c solaria.h | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/%.o: %.cpp solaria.h | $(BUILD)
	$(CXX) $(CXXFLAGS) -c $< -o $@

$(BUILD)/kernel.elf: $(OBJS) linker.ld
	$(LD) -m elf_i386 -T linker.ld -o $@ $(OBJS)

$(BUILD)/kernel.bin: $(BUILD)/kernel.elf
	$(OBJCOPY) -O binary $< $@

# The boot sector needs to know how many sectors the kernel occupies.
$(BUILD)/boot.bin: boot.asm $(BUILD)/kernel.bin
	SECT=$$(( ($$(stat -c %s $(BUILD)/kernel.bin) + 511) / 512 )); \
	$(AS) --32 --defsym KERNEL_SECTORS=$$SECT -o $(BUILD)/boot.o boot.asm && \
	$(LD) -m elf_i386 -Ttext 0x7C00 --oformat binary -o $(BUILD)/boot.bin $(BUILD)/boot.o

# Boot sector + kernel, padded to a 1.44 MB disk image
$(BUILD)/SolariaOS.img: $(BUILD)/boot.bin $(BUILD)/kernel.bin
	cat $(BUILD)/boot.bin $(BUILD)/kernel.bin > $@
	truncate -s 1474560 $@

run: all
	qemu-system-i386 -drive format=raw,file=$(BUILD)/SolariaOS.img -m 64

clean:
	rm -rf $(BUILD) SolariaOS.img

.PHONY: all run clean
