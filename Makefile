CXX = g++
CXXFLAGS = -std=c++20 -Wall -Wextra -Wpedantic -Iinclude
RELEASE_FLAGS = -O3 -march=native -flto -DNDEBUG
DEBUG_FLAGS = -g -O0 -DDEBUG

SRC_DIR = src
INC_DIR = include
TEST_DIR = tests
BUILD_DIR = build

# Separate files, so switching between release and debug never reuses the wrong build
RELEASE_TARGET = $(BUILD_DIR)/nikaru.exe
DEBUG_TARGET = $(BUILD_DIR)/nikaru-debug.exe

# The engine lives mostly in headers, so a change to any of them must trigger a rebuild
HEADERS = $(wildcard $(INC_DIR)/*.h)

# PowerShell and cmd have no `mkdir -p` or `rm`, so use the native Windows commands there
ifeq ($(OS),Windows_NT)
SHELL = cmd.exe
MAKE_DIR = mkdir $(BUILD_DIR)
REMOVE_DIR = if exist $(BUILD_DIR) rmdir /s /q $(BUILD_DIR)
REMOVE_EXE = if exist *.exe del /q *.exe
else
MAKE_DIR = mkdir -p $(BUILD_DIR)
REMOVE_DIR = rm -rf $(BUILD_DIR)
REMOVE_EXE = rm -f *.exe
endif

# Default build target
all: release

release: $(RELEASE_TARGET)

debug: $(DEBUG_TARGET)

$(RELEASE_TARGET): $(SRC_DIR)/main.cpp $(HEADERS) | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) $(RELEASE_FLAGS) $< -o $@

$(DEBUG_TARGET): $(SRC_DIR)/main.cpp $(HEADERS) | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) $(DEBUG_FLAGS) $< -o $@

$(BUILD_DIR):
	$(MAKE_DIR)

clean:
	$(REMOVE_DIR)
	$(REMOVE_EXE)

.PHONY: all release debug clean
