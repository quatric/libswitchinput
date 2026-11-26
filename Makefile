ifeq ($(strip $(DEVKITPRO)),)
$(error "Please set DEVKITPRO in your environment. export DEVKITPRO=/opt/devkitpro")
endif
DEVKITA64 ?= $(DEVKITPRO)/devkitA64
PREFIX  := $(DEVKITA64)/bin/aarch64-none-elf-
CC      := $(PREFIX)gcc
AR      := $(PREFIX)ar
LIBNX   ?= $(DEVKITPRO)/libnx

ARCH    := -D__SWITCH__ -march=armv8-a+crc+crypto -mtune=cortex-a57 -mtp=soft -fPIE \
           -ffunction-sections -fdata-sections
CFLAGS  := -O2 -Wall -Wextra $(ARCH) -Iinclude -I$(LIBNX)/include

SRCS := $(wildcard source/*.c)
OBJS := $(patsubst source/%.c,build/%.o,$(SRCS))
LIB  := lib/libswitchinput.a

all: $(LIB)

$(LIB): $(OBJS)
	@mkdir -p lib
	@rm -f $@
	$(AR) rcs $@ $^

build/%.o: source/%.c include/input_switch.h
	@mkdir -p build
	$(CC) $(CFLAGS) -c $< -o $@

install: $(LIB)
	@mkdir -p $(DESTDIR)$(DEVKITPRO)/portlibs/switch/lib $(DESTDIR)$(DEVKITPRO)/portlibs/switch/include
	cp $(LIB) $(DESTDIR)$(DEVKITPRO)/portlibs/switch/lib/
	cp include/input_switch.h $(DESTDIR)$(DEVKITPRO)/portlibs/switch/include/

clean:
	rm -rf build lib

.PHONY: all install clean
