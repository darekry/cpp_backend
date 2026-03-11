CXX = clang++
CXXFLAGS = -Wall -Wextra -std=c++17 -O2 -fPIC
LDFLAGS = -lpthread -lssl -lcrypto -lz -ldl

# ASIO - header-only library
ASIO_PATH ?= /usr/include
CXXFLAGS += -I$(ASIO_PATH) -DASIO_STANDALONE

SRC_DIR = src
BUILD_DIR = build
BIN_NAME = streaming_server
GENERATED_DIR = $(SRC_DIR)/generated

# Shared library and app targets
LIB_DIR = lib
LIB_NAME = libstreaming.so
APPS_DIR = apps

# Generated files
JS_SOURCE = public/js/binary-client.js
JS_MINIFIED = public/js/binary-client.min.js
JS_HEADER = $(GENERATED_DIR)/binary_client_js.hpp

# Use minified version for production builds
# Set USE_MINIFIED=0 to use original JS (for debugging)
USE_MINIFIED ?= 1

# Find all source files (exclude apps/ and demo/)
SOURCES = $(shell find $(SRC_DIR) -name '*.cpp' -not -path '$(SRC_DIR)/apps/*' -not -path '$(SRC_DIR)/demo/*')
OBJECTS = $(SOURCES:$(SRC_DIR)/%.cpp=$(BUILD_DIR)/%.o)

# Library objects (all except main.cpp)
LIB_SOURCES = $(filter-out $(SRC_DIR)/main.cpp,$(SOURCES))
LIB_OBJECTS = $(LIB_SOURCES:$(SRC_DIR)/%.cpp=$(BUILD_DIR)/%.o)

# Default target - build everything
all: generate $(BUILD_DIR) $(BIN_NAME) $(LIB_DIR)/$(LIB_NAME) $(APPS_DIR)/default.so

# Minify JS using Bun (run manually or as part of generate)
minify: $(JS_MINIFIED)

# Run Bun minification
$(JS_MINIFIED): $(JS_SOURCE) scripts/minify.js
	@echo "Minifying JS with Bun..."
	@bun scripts/minify.js

# Generate C++ header from JS
generate: $(JS_HEADER)

# Generate C++ header from JS source using xxd -i
# Uses minified version if USE_MINIFIED=1 (default), original otherwise
# Adds aliases for consistent naming (public_js_binary_client_js) regardless of source
ifeq ($(USE_MINIFIED),1)
$(JS_HEADER): $(JS_MINIFIED)
	@mkdir -p $(GENERATED_DIR)
	@echo "Generating header from minified JS..."
	xxd -i $(JS_MINIFIED) > $@.tmp
	sed 's/unsigned char/constexpr unsigned char/' $@.tmp > $@
	sed -i 's/unsigned int/constexpr unsigned int/' $@
	@echo "" >> $@
	@echo "// Aliases for consistent naming" >> $@
	@echo "#define public_js_binary_client_js public_js_binary_client_min_js" >> $@
	@echo "#define public_js_binary_client_js_len public_js_binary_client_min_js_len" >> $@
	rm -f $@.tmp
	@echo "Generated: $@ (from minified JS)"
else
$(JS_HEADER): $(JS_SOURCE)
	@mkdir -p $(GENERATED_DIR)
	@echo "Generating header from original JS (USE_MINIFIED=0)..."
	xxd -i $< > $@.tmp
	sed 's/unsigned char/constexpr unsigned char/' $@.tmp > $@
	sed -i 's/unsigned int/constexpr unsigned int/' $@
	rm -f $@.tmp
	@echo "Generated: $@ (from original JS)"
endif

# Create build directories
$(BUILD_DIR):
	mkdir -p $(BUILD_DIR)/ws $(BUILD_DIR)/components $(BUILD_DIR)/binary $(BUILD_DIR)/ui $(BUILD_DIR)/app

# Create lib and apps directories
$(LIB_DIR):
	mkdir -p $(LIB_DIR)

$(APPS_DIR):
	mkdir -p $(APPS_DIR)

# Link executable (no -lstreaming needed - server includes all code directly)
$(BIN_NAME): $(OBJECTS)
	$(CXX) $(CXXFLAGS) -o $@ $^ $(LDFLAGS)
	@echo "Build complete: $(BIN_NAME)"

# Build shared library (all objects except main.cpp)
$(LIB_DIR)/$(LIB_NAME): $(BUILD_DIR) $(LIB_DIR) $(LIB_OBJECTS)
	$(CXX) -shared -o $@ $(LIB_OBJECTS) $(LDFLAGS)
	@echo "Build complete: $@"

# Build default app .so
$(APPS_DIR)/default.so: $(LIB_DIR)/$(LIB_NAME) $(APPS_DIR) src/apps/default_app.cpp
	$(CXX) -shared -fPIC -o $@ src/apps/default_app.cpp -L./$(LIB_DIR) -lstreaming -Wl,-rpath,'$$ORIGIN/../lib'
	@echo "Build complete: $@"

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
	rm -rf $(BUILD_DIR) $(BIN_NAME) $(JS_MINIFIED) $(JS_HEADER) $(LIB_DIR) $(APPS_DIR)/*.so
	@echo "Cleaned: $(BUILD_DIR) $(BIN_NAME) $(JS_MINIFIED) $(JS_HEADER) $(LIB_DIR) $(APPS_DIR)/*.so"

# Run with default app
run: $(BIN_NAME) $(LIB_DIR)/$(LIB_NAME) $(APPS_DIR)/default.so
	./$(BIN_NAME) --app ./$(APPS_DIR)/default.so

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