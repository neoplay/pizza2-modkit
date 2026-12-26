# Cross-compiles with MinGW-w64: make | make package | make test GAME_DIR=/path/to/game
CC      := i686-w64-mingw32-gcc
WINDRES := i686-w64-mingw32-windres
CFLAGS  := -std=gnu11 -O2 -Wall -Wextra -finput-charset=UTF-8
LDFLAGS := -static -mwindows -s
LDLIBS  := -lole32 -lshell32 -lgdi32 -luuid

BUILD   := build
EXE     := $(BUILD)/Pizza2-Modkit.exe
CRASHLOG := $(BUILD)/modkit_crashlog.dll
PACKAGE := $(BUILD)/Pizza2-Modkit
OBJECTS := $(patsubst src/%.c,$(BUILD)/%.o,$(wildcard src/*.c)) $(BUILD)/app.o

$(EXE): $(OBJECTS)
	$(CC) $(LDFLAGS) -o $@ $^ $(LDLIBS)

$(BUILD)/%.o: src/%.c $(wildcard src/*.h) Makefile | $(BUILD)
	$(CC) $(CFLAGS) -c -o $@ $<

# Loaded by the patched game, embedded in the program. The version in its reports comes from git.
VERSION := $(shell git describe --always --dirty 2>/dev/null || echo unknown)
$(BUILD)/version: FORCE | $(BUILD)
	@echo '$(VERSION)' | cmp -s - $@ || echo '$(VERSION)' > $@

$(CRASHLOG): src/crashlog/crashlog.c $(BUILD)/version Makefile
	$(CC) $(CFLAGS) -DMODKIT_VERSION='"$(VERSION)"' -shared -static -s -Wl,--no-insert-timestamp -o $@ $< $(LDLIBS)

$(BUILD)/app.o: src/app.rc src/app.manifest $(CRASHLOG) | $(BUILD)
	$(WINDRES) -I src -I $(BUILD) $< $@

$(BUILD):
	mkdir -p $@

package: $(EXE)
	rm -rf $(PACKAGE) $(PACKAGE).zip
	mkdir -p $(PACKAGE)
	cp -r $(EXE) README.md levels third_party/cnc-ddraw $(PACKAGE)/
	cd $(BUILD) && python3 -m zipfile -c Pizza2-Modkit.zip Pizza2-Modkit

test: $(EXE)
	tests/run_tests.sh "$(GAME_DIR)"

format:
	clang-format -i src/*.c src/*.h src/crashlog/*.c

clean:
	rm -rf $(BUILD)

.PHONY: package test format clean FORCE
