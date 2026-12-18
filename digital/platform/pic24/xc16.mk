# PIC24 firmware build without MPLAB X: make -f xc16.mk
# Links platform/pic24 (main.c, platform.c, lib/) with core/src.

XC16 ?= /opt/microchip/xc16/v2.10/bin
CC := $(XC16)/xc16-gcc
B2H := $(XC16)/xc16-bin2hex
# WSL can use the Windows installation when Linux XC16 is absent.
WIN_XC16 := /mnt/c/Program Files/Microchip/xc16/v2.10/bin
ifeq ($(wildcard $(CC)),)
ifneq ($(shell test -x "$(WIN_XC16)/xc16-gcc.exe" && echo yes),)
CC := "$(WIN_XC16)/xc16-gcc.exe"
B2H := "$(WIN_XC16)/xc16-bin2hex.exe"
endif
endif
MCU := 24FJ64GA002
# Linker script from the xc16 support directory
LINKER_SCRIPT := p$(MCU).gld

ROOT := ../..
BUILD := build/xc16
TARGET := $(BUILD)/gfbaf

# Sources
SRCS := main.c platform.c $(filter-out lib/uart.c,$(wildcard lib/*.c)) $(wildcard lib/*.s) \
        $(wildcard $(ROOT)/core/src/*.c)
OBJS := $(patsubst %,$(BUILD)/%.o,$(subst ../,,$(SRCS))) # ../ stripped

# Flags
CFLAGS := -mcpu=$(MCU) -omf=elf -O2 -Wall -msfr-warn=off \
          -Werror=overflow -Werror=div-by-zero \
          -I$(ROOT)/core/include -I. -MMD -MP \
          -DLCD_ROTATION=1 -DLCD_TAB=LCD_TAB_BLACK # landscape, matches SCREEN_WIDTH x SCREEN_HEIGHT; RGB order
LDFLAGS := -mcpu=$(MCU) -omf=elf \
           -Wl,--script=$(LINKER_SCRIPT),--heap=0,--stack=16,--check-sections,--data-init,--pack-data,--handles,--isr,--report-mem,-Map=$(TARGET).map

# Targets
all: $(TARGET).hex

$(TARGET).hex: $(TARGET).elf
	$(B2H) $< -a -omf=elf

$(TARGET).elf: $(OBJS)
	$(CC) $(LDFLAGS) -o $@ $^

# core/ sources, object path mirrors the source path
$(BUILD)/%.o: $(ROOT)/%
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

# platform/pic24 sources
$(BUILD)/%.o: %
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -rf $(BUILD)

-include $(OBJS:.o=.d)
.PHONY: all clean
