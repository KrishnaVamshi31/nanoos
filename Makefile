# nanoOS -- a small RISC-V kernel for QEMU's 'virt' machine.
#
#   make          build the kernel (and the user programs baked into it)
#   make run      boot it under QEMU   (quit with Ctrl-A then X)
#   make debug    boot it halted, waiting for GDB on port 26000
#   make gdb      attach GDB to a 'make debug' session
#   make clean

.DEFAULT_GOAL := all

K = kernel
U = user
BUILD = build

# Ubuntu ships the cross compiler under several names. Take whichever is
# installed rather than making the reader guess.
TOOLPREFIX := $(shell \
	if riscv64-unknown-elf-objdump -i >/dev/null 2>&1; then echo 'riscv64-unknown-elf-'; \
	elif riscv64-linux-gnu-objdump -i >/dev/null 2>&1; then echo 'riscv64-linux-gnu-'; \
	elif riscv64-elf-objdump -i >/dev/null 2>&1; then echo 'riscv64-elf-'; \
	else echo 'NONE'; fi)

ifeq ($(TOOLPREFIX),NONE)
$(error No RISC-V cross compiler found. See README.md for the install command.)
endif

CC      = $(TOOLPREFIX)gcc
LD      = $(TOOLPREFIX)ld
OBJCOPY = $(TOOLPREFIX)objcopy
OBJDUMP = $(TOOLPREFIX)objdump

CFLAGS  = -Wall -Wextra -Werror -O -g -MD -MP
CFLAGS += -ffreestanding -nostdlib -fno-common -fno-builtin
CFLAGS += -mcmodel=medany          # reach anything within +/-2 GiB of the PC
CFLAGS += -fno-stack-protector -fno-pie -no-pie
CFLAGS += -fno-omit-frame-pointer
CFLAGS += -I$(K)
# Linker relaxation assumes a gp register we never set up.
CFLAGS += -mno-relax

LDFLAGS = -z max-page-size=4096

# ---------------------------------------------------------------------------
# User programs. Each is linked standalone at USERBASE and flattened to a raw
# binary, which kernel/userimg.S splices into the kernel image.
# ---------------------------------------------------------------------------

UPROGS = init hello count crash
UBINS  = $(patsubst %, $(BUILD)/user/%.bin, $(UPROGS))
ULIB   = $(BUILD)/user/usys.o $(BUILD)/user/ulib.o

$(BUILD)/user:
	@mkdir -p $(BUILD)/user

$(BUILD)/user/%.o: $(U)/%.c | $(BUILD)/user
	$(CC) $(CFLAGS) -c -o $@ $<

$(BUILD)/user/%.o: $(U)/%.S | $(BUILD)/user
	$(CC) $(CFLAGS) -c -o $@ $<

$(BUILD)/user/%.elf: $(BUILD)/user/%.o $(ULIB) $(U)/user.ld
	$(LD) $(LDFLAGS) -T $(U)/user.ld -o $@ $(ULIB) $<

$(BUILD)/user/%.bin: $(BUILD)/user/%.elf
	$(OBJCOPY) -O binary $< $@

# ---------------------------------------------------------------------------
# The kernel.
# ---------------------------------------------------------------------------

KSRC_C = $(wildcard $(K)/*.c)
KSRC_S = $(wildcard $(K)/*.S)
KOBJS  = $(patsubst $(K)/%.c, $(BUILD)/%.o, $(KSRC_C)) \
         $(patsubst $(K)/%.S, $(BUILD)/%.o, $(KSRC_S))

KERNEL = $(BUILD)/kernel.elf

$(BUILD):
	@mkdir -p $(BUILD)

$(BUILD)/%.o: $(K)/%.c | $(BUILD)
	$(CC) $(CFLAGS) -c -o $@ $<

$(BUILD)/%.o: $(K)/%.S | $(BUILD)
	$(CC) $(CFLAGS) -c -o $@ $<

# .incbin reads the user binaries at assembly time, so they must exist first.
$(BUILD)/userimg_data.o: $(UBINS)

$(KERNEL): $(KOBJS) $(K)/kernel.ld
	$(LD) $(LDFLAGS) -T $(K)/kernel.ld -o $@ $(KOBJS)
	@$(OBJDUMP) -S $@ > $(BUILD)/kernel.asm
	@$(OBJDUMP) -t $@ | sed '1,/SYMBOL TABLE/d; s/ .* / /; /^$$/d' | sort > $(BUILD)/kernel.sym
	@echo "built $@"

all: $(KERNEL)

# ---------------------------------------------------------------------------
# Running.
#
# -bios default loads OpenSBI, which sets the machine up and hands control to
# our kernel in supervisor mode. -nographic wires the emulated serial port to
# this terminal, which is why our UART driver is enough to talk to you.
# ---------------------------------------------------------------------------

QEMU = qemu-system-riscv64
QEMUOPTS  = -machine virt -bios default -kernel $(KERNEL)
QEMUOPTS += -m 128M -smp 1 -nographic

run: $(KERNEL)
	@echo "--- QEMU: quit with Ctrl-A then X ---"
	@$(QEMU) $(QEMUOPTS)

debug: $(KERNEL)
	@echo "--- QEMU halted, waiting for GDB on :26000 (run 'make gdb') ---"
	@$(QEMU) $(QEMUOPTS) -S -gdb tcp::26000

gdb:
	gdb-multiarch $(KERNEL) -ex 'set architecture riscv:rv64' -ex 'target remote :26000'

# Boot and drive the shell through a scripted tour, no keyboard needed.
demo: $(KERNEL)
	@python3 scripts/demo.py

clean:
	rm -rf $(BUILD)

.PHONY: all run debug gdb demo clean
.PRECIOUS: $(BUILD)/user/%.o $(BUILD)/user/%.elf

-include $(BUILD)/*.d $(BUILD)/user/*.d
