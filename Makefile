CXX = g++
CXXFLAGS = -std=c++20 -Wall -Wextra -Iinclude
RELEASE_FLAGS = -O3 -march=native -flto -DNDEBUG
DEBUG_FLAGS = -g -O0 -DDEBUG

SRC_DIR = src
INC_DIR = include
TEST_DIR = tests
BUILD_DIR = build

TARGET = $(BUILD_DIR)/nikaru.exe

# Default build target
all: release

release: CXXFLAGS += $(RELEASE_FLAGS)
release: $(TARGET)

debug: CXXFLAGS += $(DEBUG_FLAGS)
debug: $(TARGET)

$(TARGET): $(SRC_DIR)/main.cpp | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) $< -o $@

$(BUILD_DIR):
	mkdir -p $(BUILD_DIR)

clean:
	rm -rf $(BUILD_DIR) *.exe

.PHONY: all release debug clean
