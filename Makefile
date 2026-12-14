CXX      := clang++
# Matches .vscode/tasks.json (-std=c++20). Bump to c++23 / c++26 if you want
# newer language features -- this toolchain supports all of them.
STD      ?= c++20
CXXFLAGS ?= -std=$(STD) -Wall -Wextra -g -O2

TARGET   := app

$(TARGET): main.cpp
	$(CXX) $(CXXFLAGS) $< -o $@

run: $(TARGET)
	./$(TARGET)

clean:
	rm -f $(TARGET) out.ppm
	rm -rf $(TARGET).dSYM

.PHONY: run clean
