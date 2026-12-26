# Cross-compiles with MinGW-w64: make | make package | make test GAME_DIR=/path/to/game
CC      := i686-w64-mingw32-gcc
WINDRES := i686-w64-mingw32-windres
CFLAGS  := -std=gnu11 -O2 -Wall -Wextra -finput-charset=UTF-8
LDFLAGS := -static -mwindows -s
LDLIBS  := -lole32 -lshell32 -lgdi32 -luuid

BUILD   := build
EXE     := $(BUILD)/PC2-ModKit.exe
PACKAGE := $(BUILD)/PC2-ModKit
OBJECTS := $(patsubst src/%.c,$(BUILD)/%.o,$(wildcard src/*.c)) $(BUILD)/app.o

$(EXE): $(OBJECTS)
	$(CC) $(LDFLAGS) -o $@ $^ $(LDLIBS)

$(BUILD)/%.o: src/%.c $(wildcard src/*.h) Makefile | $(BUILD)
	$(CC) $(CFLAGS) -c -o $@ $<

$(BUILD)/app.o: src/app.rc src/app.manifest | $(BUILD)
	$(WINDRES) -I src $< $@

$(BUILD):
	mkdir -p $@

package: $(EXE)
	rm -rf $(PACKAGE) $(PACKAGE).zip
	mkdir -p $(PACKAGE)
	cp -r $(EXE) README.md levels third_party/cnc-ddraw $(PACKAGE)/
	cd $(BUILD) && python3 -m zipfile -c PC2-ModKit.zip PC2-ModKit

test: $(EXE)
	tests/run_tests.sh "$(GAME_DIR)"

format:
	clang-format -i src/*.c src/*.h

clean:
	rm -rf $(BUILD)

.PHONY: package test format clean
