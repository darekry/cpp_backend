CXX = clang++
CXXFLAGS = -Wall -Wextra -std=c++17 -O2
LDFLAGS = -lpthread -lcjson -lssl -lcrypto -lz

# ASIO - header-only library
ASIO_PATH ?= /usr/include
CXXFLAGS += -I$(ASIO_PATH) -DASIO_STANDALONE

SRC_DIR = src
BUILD_DIR = build
BIN_NAME = streaming_server
GENERATED_DIR = $(SRC_DIR)/generated

# Generated JS header
JS_HEADER = $(GENERATED_DIR)/binary_client_js.hpp
JS_SOURCE = public/js/binary-client.js
JS_MINIFIED = public/js/binary-client.min.js

# Find all source files
SOURCES = $(shell find $(SRC_DIR) -name '*.cpp')
OBJECTS = $(SOURCES:$(SRC_DIR)/%.cpp=$(BUILD_DIR)/%.o)

# Default target
all: $(JS_HEADER) $(BUILD_DIR) $(BIN_NAME)

# Minify JS with Bun (fallback to copy if Bun not available)
$(JS_MINIFIED): $(JS_SOURCE)
	@which bun > /dev/null 2>&1 && bun build $< --outfile $@ --minify || cp $< $@
	@echo "Minified: $@"

# Generate JS header from minified JS using xxd -i
$(JS_HEADER): $(JS_MINIFIED)
	@mkdir -p $(GENERATED_DIR)
	xxd -i $< > $@.tmp
	sed 's/unsigned char/constexpr unsigned char/' $@.tmp > $@
	sed -i 's/unsigned int/constexpr unsigned int/' $@
	rm -f $@.tmp
	@echo "Generated: $@"

# Create build directories
$(BUILD_DIR):
	mkdir -p $(BUILD_DIR)/ws $(BUILD_DIR)/components $(BUILD_DIR)/demo $(BUILD_DIR)/binary $(BUILD_DIR)/ui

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