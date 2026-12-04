GBDK_HOME ?= $(HOME)/gbdk
LCC       := $(GBDK_HOME)/bin/lcc

ROM_NAME  := morse-wiz
ROM       := build/$(ROM_NAME).gbc

# -Wm-yC: Game Boy Color only (a DMG shows a "needs a GBC" message).
CFLAGS    := -Isrc -Isrc/core
# -Wl-yt0x1B -Wl-ya1: MBC5 + 8 KiB battery-backed RAM, for the save slots.
LDFLAGS   := -Wm-yC -Wm-yn"MORSEWIZ" -Wl-yt0x1B -Wl-yo2 -Wl-ya1

SRCS      := $(wildcard src/*.c src/core/*.c)
OBJS      := $(patsubst src/%.c,build/%.o,$(SRCS))

HOST_CC   ?= cc
HOST_TEST := build/host/test_core

PYTHON    ?= python3
IMAGE     ?= morse-wiz-build

.PHONY: all test smoke check screenshots clean docker-image

all: $(ROM)

$(ROM): $(OBJS)
	$(LCC) $(LDFLAGS) -o $@ $(OBJS)

build/%.o: src/%.c $(wildcard src/*.h src/core/*.h)
	@mkdir -p $(dir $@)
	$(LCC) $(CFLAGS) -c -o $@ $<

# Core logic compiled for the host and unit tested (no GBDK needed).
test: $(HOST_TEST)
	./$(HOST_TEST)

$(HOST_TEST): tests/test_core.c $(wildcard src/core/*.c src/core/*.h)
	@mkdir -p $(dir $@)
	$(HOST_CC) -std=c99 -Wall -Wextra -Werror -Isrc/core -o $@ tests/test_core.c $(wildcard src/core/*.c)

# Boot the ROM in a headless emulator (PyBoy) and drive every screen.
# Screenshots land in build/smoke.
smoke: $(ROM)
	$(PYTHON) tools/smoke.py $(ROM) build/smoke

check: test all smoke

# Regenerate the README images in docs/img.
screenshots: $(ROM)
	$(PYTHON) tools/screenshots.py $(ROM) docs/img

clean:
	rm -rf build

# Run any target inside the build container, so the host needs only Docker:
#   make docker-all   make docker-test   make docker-check
docker-image:
	docker build -q -t $(IMAGE) .

docker-%: docker-image
	docker run --rm -u $$(id -u):$$(id -g) -e HOME=/tmp -v "$(CURDIR)":/src $(IMAGE) make $*
