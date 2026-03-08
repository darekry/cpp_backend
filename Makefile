CXX = clang++
CXXFLAGS = -Wall -Wextra -std=c++17 -O2
LDFLAGS = -lpthread -lcjson -lssl -lcrypto -lz

# ASIO - header-only library
ASIO_PATH ?= /usr/include
CXXFLAGS += -I$(ASIO_PATH) -DASIO_STANDALONE

SRC_DIR = src
BUILD_DIR = build
BIN_NAME = streaming_server

# Find all source files
SOURCES = $(shell find $(SRC_DIR) -name '*.cpp')
OBJECTS = $(SOURCES:$(SRC_DIR)/%.cpp=$(BUILD_DIR)/%.o)

# Default target
all: $(BUILD_DIR) $(BIN_NAME)

# Create build directories
$(BUILD_DIR):
	mkdir -p $(BUILD_DIR)/ws $(BUILD_DIR)/components $(BUILD_DIR)/demo

# Link
$(BIN_NAME): $(OBJECTS)
	$(CXX) $(CXXFLAGS) -o $@ $^ $(LDFLAGS)
	@echo "Build complete: $(BIN_NAME)"

# Compile
$(BUILD_DIR)/%.o: $(SRC_DIR)/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -c $< -o $@

# Clean
clean:
	rm -rf $(BUILD_DIR) $(BIN_NAME)

# Run
run: $(BIN_NAME)
	./$(BIN_NAME)

# Debug build
debug: CXXFLAGS += -g -O0 -DDEBUG
debug: clean all

# Install dependencies (Ubuntu/Debian)
install-deps:
	sudo apt update
	sudo apt install -y build-essential libasio-dev libcjson-dev libssl-dev

# Install dependencies (Fedora)
install-deps-fedora:
	sudo dnf install -y gcc-c++ make asio-devel cjson-devel openssl-devel

.PHONY: all clean run debug install-deps install-deps-fedora