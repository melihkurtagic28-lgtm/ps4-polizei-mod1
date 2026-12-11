# ============================================================================
#  Makefile  -  PS4_Polizei_Mod
# ----------------------------------------------------------------------------
#  Build:  make          ->  PS4_Polizei_Mod.bin (payload ELF, loaded by your
#                            payload launcher / GoldHEN)
#          make clean
#
#  Set the toolchain path once:
#      export OO_PS4_TOOLCHAIN=/path/to/OpenOrbis-PS4-Toolchain
#  Host folder inside the toolchain is usually "linux"; on a Mac install use
#  "macos". Override with:  make HOST=macos
# ============================================================================

OO_PS4_TOOLCHAIN ?= /opt/ps4/OpenOrbis-PS4-Toolchain
HOST             ?= linux

CC  := $(OO_PS4_TOOLCHAIN)/bin/$(HOST)/clang
LD  := $(OO_PS4_TOOLCHAIN)/bin/$(HOST)/ld.lld

TARGET  := PS4_Polizei_Mod.bin
BUILD   := build

SRC := \
	main.c \
	invoker.c \
	ui.c \
	police_systems.c \
	callouts.c

OBJ := $(addprefix $(BUILD)/,$(SRC:.c=.o))

CFLAGS := \
	--target=x86_64-pc-freebsd12-elf \
	-fPIC -funwind-tables -O2 -g \
	-Wall -Wextra -Wno-unused-parameter \
	-std=gnu11 \
	-I. \
	-I$(OO_PS4_TOOLCHAIN)/include

LDFLAGS := \
	-m elf_x86_64 -pie \
	-T linker.x \
	--eh-frame-hdr \
	--entry=main \
	-L$(OO_PS4_TOOLCHAIN)/lib

LDLIBS  := -lc -lkernel

.PHONY: all clean

all: $(TARGET)

$(TARGET): $(OBJ) linker.x
	$(LD) $(LDFLAGS) -o $@ $(OBJ) $(LDLIBS)
	@echo "built payload: $(TARGET)"

$(BUILD)/%.o: %.c natives.h
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -rf $(BUILD) $(TARGET)
