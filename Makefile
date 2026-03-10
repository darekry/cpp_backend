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
JS_HEADER = $(GENERATED_DIR)/binary_client_js.hpp

# Find all source files (exclude apps/ and demo/)
SOURCES = $(shell find $(SRC_DIR) -name '*.cpp' -not -path '$(SRC_DIR)/apps/*' -not -path '$(SRC_DIR)/demo/*')
OBJECTS = $(SOURCES:$(SRC_DIR)/%.cpp=$(BUILD_DIR)/%.o)

# Library objects (all except main.cpp)
LIB_SOURCES = $(filter-out $(SRC_DIR)/main.cpp,$(SOURCES))
LIB_OBJECTS = $(LIB_SOURCES:$(SRC_DIR)/%.cpp=$(BUILD_DIR)/%.o)

# Default target - build everything
all: generate $(BUILD_DIR) $(BIN_NAME) $(LIB_DIR)/$(LIB_NAME) $(APPS_DIR)/default.so

# Generate C++ header from JS using xxd -i (no minification)
generate: $(JS_HEADER)

# Generate C++ header from JS source using xxd -i (no minification)
$(JS_HEADER): $(JS_SOURCE)
	@mkdir -p $(GENERATED_DIR)
	xxd -i $< > $@.tmp
	sed 's/unsigned char/constexpr unsigned char/' $@.tmp > $@
	sed -i 's/unsigned int/constexpr unsigned int/' $@
	rm -f $@.tmp
	@echo "Generated: $@"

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