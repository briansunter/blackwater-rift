GBDK_HOME ?= $(if $(wildcard .tools/gbdk/bin/lcc),.tools/gbdk,../pogo2/.tools/gbdk)
LCC := $(GBDK_HOME)/bin/lcc

PROJECT := blackwater-rift
ROM := dist/$(PROJECT).gb
WEB_ROM := public/roms/$(PROJECT).gb
SRC := src-rom/main.c src-rom/game-logic.c src-rom/enemies.c src-rom/bosses.c src-rom/password.c src-rom/assets.c
ROM_OBJ_DIR := test-artifacts/rom-obj
ROM_OBJECTS := $(patsubst src-rom/%.c,$(ROM_OBJ_DIR)/%.o,$(SRC))
HEADERS := src-rom/assets.h src-rom/game-logic.h src-rom/game-logic-internal.h

LCCFLAGS := -Wf--max-allocs-per-node200000 -Wm-ynBLACKWATER -Wm-yt0x03 -Wm-yo4 -Wm-ya1

HOST_CC ?= cc
HOST_CFLAGS := -std=c99 -Wall -Wextra -Wno-unused-parameter -O0 -g -Isrc-rom

DEBUG_ROM := test-artifacts/blackwater-rift-debug.gb

.PHONY: all clean check-gbdk test-c test-e2e render-art debug-rom

all: $(WEB_ROM)

check-gbdk:
	@test -x "$(LCC)" || (echo "GBDK lcc not found at $(LCC). Run npm run setup:gbdk first." && exit 1)

$(ROM_OBJ_DIR)/%.o: src-rom/%.c $(HEADERS) Makefile | check-gbdk
	@mkdir -p $(ROM_OBJ_DIR)
	$(LCC) $(LCCFLAGS) -c -o $@ $<

$(ROM): $(ROM_OBJECTS) | check-gbdk
	@mkdir -p dist
	$(LCC) $(LCCFLAGS) -o $(ROM) $(ROM_OBJECTS)

$(WEB_ROM): $(ROM)
	@mkdir -p public/roms
	cp $(ROM) $(WEB_ROM)

test-c:
	@mkdir -p test-artifacts
	$(HOST_CC) $(HOST_CFLAGS) -o test-artifacts/test-logic test/c/test_logic.c src-rom/game-logic.c src-rom/enemies.c src-rom/bosses.c src-rom/password.c
	./test-artifacts/test-logic

# Debug build with a linker map so the headless e2e harness can find symbols.
debug-rom: $(ROM_OBJECTS) | check-gbdk
	@mkdir -p test-artifacts
	$(LCC) $(LCCFLAGS) -Wl-m -o $(DEBUG_ROM) $(ROM_OBJECTS)

test-e2e: debug-rom
	node --test test/e2e/play.test.mjs

render-art:
	node scripts/render-art.mjs

clean:
	rm -rf dist public/roms/$(PROJECT).gb site-dist test-artifacts artifacts a.ihx a.lk a.map a.noi
