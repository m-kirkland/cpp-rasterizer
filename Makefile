CXX      := clang++
# Matches .vscode/tasks.json (-std=c++20). Bump to c++23 / c++26 if you want
# newer language features -- this toolchain supports all of them.
STD      ?= c++20
CXXFLAGS ?= -std=$(STD) -Wall -Wextra -g -O2

# SDL3 (Homebrew keg). No sdl3-config script ships with the formula, so ask brew
# for the prefix. Override with: make SDL3_PREFIX=/path/to/sdl3
SDL3_PREFIX ?= $(shell brew --prefix sdl3 2>/dev/null)
SDL3_CFLAGS := -I$(SDL3_PREFIX)/include
SDL3_LIBS   := -L$(SDL3_PREFIX)/lib -lSDL3

TARGET   := app

$(TARGET): main.cpp
	$(CXX) $(CXXFLAGS) $(SDL3_CFLAGS) $< -o $@ $(SDL3_LIBS)

run: $(TARGET)
	./$(TARGET)

clean:
	rm -f $(TARGET) out.ppm
	rm -rf $(TARGET).dSYM

.PHONY: run clean
