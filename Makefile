# Cross-compiles with MinGW-w64: make | make package | make test GAME_DIR=/path/to/game
CC      := i686-w64-mingw32-gcc
WINDRES := i686-w64-mingw32-windres
CFLAGS  := -std=gnu11 -O2 -Wall -Wextra -finput-charset=UTF-8
LDFLAGS := -static -mwindows -s
LDLIBS  := -lole32 -lshell32 -lgdi32 -luuid -lcomctl32

BUILD   := build
EXE     := $(BUILD)/Pizza2-Modkit.exe
EDITOR  := $(BUILD)/Pizza2-Mapeditor.exe
CRASHLOG := $(BUILD)/modkit_crashlog.dll
SPEED   := $(BUILD)/modkit_speed.dll
TRAINING := $(BUILD)/modkit_training.dll
GUESTS  := $(BUILD)/modkit_guests.dll
PACKAGE := $(BUILD)/Pizza2-Modkit
OBJECTS := $(patsubst src/%.c,$(BUILD)/%.o,$(wildcard src/*.c)) $(BUILD)/app.o

# The editor uses these parts of the mod-kit.
SHARED  := common game_dir level pak sprite tga theme
EDITOR_OBJECTS := $(patsubst src/editor/%.c,$(BUILD)/editor/%.o,$(wildcard src/editor/*.c)) \
                  $(SHARED:%=$(BUILD)/%.o) $(BUILD)/editor/resources.o

all: $(EXE) $(EDITOR)

$(EXE): $(OBJECTS)
	$(CC) $(LDFLAGS) -o $@ $^ $(LDLIBS)

$(EDITOR): $(EDITOR_OBJECTS)
	$(CC) $(LDFLAGS) -o $@ $^ $(LDLIBS) -lmsimg32

$(BUILD)/editor/%.o: src/editor/%.c $(wildcard src/editor/*.h) $(wildcard src/*.h) Makefile | $(BUILD)
	$(CC) $(CFLAGS) -c -o $@ $<

$(BUILD)/editor/resources.o: src/editor/editor.rc src/app.manifest src/pizza.ico | $(BUILD)
	$(WINDRES) -I src/editor $< $@

$(BUILD)/%.o: src/%.c $(wildcard src/*.h) Makefile | $(BUILD)
	$(CC) $(CFLAGS) -c -o $@ $<

# Loaded by the patched game, embedded in the program. The version in its reports comes from git.
VERSION := $(shell git describe --tags --always --dirty 2>/dev/null || echo unknown)
$(BUILD)/version: FORCE | $(BUILD)
	@echo '$(VERSION)' | cmp -s - $@ || echo '$(VERSION)' > $@

$(CRASHLOG): src/crashlog/crashlog.c $(BUILD)/version Makefile
	$(CC) $(CFLAGS) -DMODKIT_VERSION='"$(VERSION)"' -shared -static -s -Wl,--no-insert-timestamp -o $@ $< $(LDLIBS)

$(SPEED): src/speed/speed.c Makefile | $(BUILD)
	$(CC) $(CFLAGS) -shared -static -s -Wl,--no-insert-timestamp -o $@ $<

# The texts of the game are in code page 1252.
$(TRAINING): src/training/training.c src/messages.h Makefile | $(BUILD)
	$(CC) $(CFLAGS) -fexec-charset=CP1252 -shared -static -s -Wl,--no-insert-timestamp -o $@ $<

$(GUESTS): src/guests/guests.c src/guests/recipe.c src/guests/recipe.h src/messages.h Makefile | $(BUILD)
	$(CC) $(CFLAGS) -fexec-charset=CP1252 -shared -static -s -Wl,--no-insert-timestamp -o $@ $(filter %.c,$^)

$(BUILD)/app.o: src/app.rc src/app.manifest src/pizza.ico $(CRASHLOG) $(SPEED) $(TRAINING) $(GUESTS) | $(BUILD)
	$(WINDRES) -I src -I $(BUILD) $< $@

$(BUILD):
	mkdir -p $@/editor

package: all
	rm -rf $(PACKAGE) $(PACKAGE).zip
	mkdir -p $(PACKAGE)
	cp -r $(EXE) $(EDITOR) README.md README.de.md LICENSE levels third_party/cnc-ddraw $(PACKAGE)/
	cd $(BUILD) && python3 -m zipfile -c Pizza2-Modkit.zip Pizza2-Modkit

test: all
	tests/run_tests.sh "$(GAME_DIR)"

format:
	clang-format -i src/*.c src/*.h src/crashlog/*.c src/speed/*.c src/training/*.c src/guests/*.c src/editor/*.c src/editor/*.h

clean:
	rm -rf $(BUILD)

.PHONY: all package test format clean FORCE
