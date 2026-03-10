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

# Generated files
JS_SOURCE = public/js/binary-client.js
JS_MINIFIED = public/js/binary-client.min.js
JS_HEADER = $(GENERATED_DIR)/binary_client_js.hpp

# Find all source files
SOURCES = $(shell find $(SRC_DIR) -name '*.cpp')
OBJECTS = $(SOURCES:$(SRC_DIR)/%.cpp=$(BUILD_DIR)/%.o)

# Default target - build everything
all: generate $(BUILD_DIR) $(BIN_NAME)

# Generate all generated files (JS minified + C++ header)
generate: $(JS_HEADER)

# Minify JS (uses terser/bun if available, otherwise copies)
minify: $(JS_MINIFIED)

# Minify JS with Bun or terser (fallback to copy if not available)
$(JS_MINIFIED): $(JS_SOURCE)
	@mkdir -p $(dir $@)
	@if which bun > /dev/null 2>&1; then \
		echo "Minifying with Bun..."; \
		bun build $< --outfile $@ --minify; \
	elif which terser > /dev/null 2>&1; then \
		echo "Minifying with terser..."; \
		terser $< -o $@; \
	elif which uglifyjs > /dev/null 2>&1; then \
		echo "Minifying with uglifyjs..."; \
		uglifyjs $< -o $@; \
	else \
		echo "No minifier found (bun/terser/uglifyjs), copying as-is..."; \
		cp $< $@; \
	fi
	@echo "Created: $@"

# Generate C++ header from minified JS using xxd -i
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

# Compile - main.o depends on generated header
$(BUILD_DIR)/main.o: $(SRC_DIR)/main.cpp $(JS_HEADER)
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -c $< -o $@

# Compile other files
$(BUILD_DIR)/%.o: $(SRC_DIR)/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -c $< -o $@

# Clean - removes all generated and build files
clean:
	rm -rf $(BUILD_DIR) $(BIN_NAME) $(JS_MINIFIED) $(JS_HEADER)
	@echo "Cleaned: $(BUILD_DIR) $(BIN_NAME) $(JS_MINIFIED) $(JS_HEADER)"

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

.PHONY: all generate minify clean run debug install-deps install-deps-fedora