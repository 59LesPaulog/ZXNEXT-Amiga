# AmigaNext control CPU firmware (RV32IM, PicoRV32)
# Needs clang + ld.lld (any recent LLVM) or set CC/LD to a riscv32 GCC.
CC      := clang
LD      := ld.lld
OBJCOPY := llvm-objcopy
TARGET  := --target=riscv32-unknown-elf -march=rv32im -mabi=ilp32
CFLAGS  := $(TARGET) -Os -ffreestanding -fno-common -fno-strict-aliasing -ffunction-sections -fdata-sections \
           $(EXTRA) -Wall -Wno-unused-function -Wno-initializer-overrides -Wno-empty-body -I. -Ifatfs -Iinclude
SRCS    := main.c lib.c sd.c fdd.c osd.c input.c ide.c fatfs/ff.c fatfs/ffunicode.c
OBJS    := $(patsubst %.c,build/%.o,$(SRCS)) build/start.o

all: build/fw.hex

build/%.o: %.c $(wildcard *.h fatfs/*.h)
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

build/start.o: start.S
	@mkdir -p build
	$(CC) $(TARGET) -c $< -o $@

build/fw.elf: $(OBJS) link.ld
	$(LD) -T link.ld --gc-sections -o $@ $(OBJS)

build/fw.bin: build/fw.elf
	$(OBJCOPY) -O binary $< $@

# one 32-bit little-endian word per line for $readmemh, padded to 96 KB
build/fw.hex: build/fw.bin
	python3 tools/bin2hex.py $< $@ 24576
	@echo "firmware: $$(stat -c %s $<) bytes of 98304"

clean:
	rm -rf build
