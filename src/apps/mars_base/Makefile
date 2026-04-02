# App Makefile - mars_base.so
CXX = clang++
CXXFLAGS_BASE = -Wall -Wextra -std=c++23 -O3 -march=native
CXXFLAGS_SHARED = $(CXXFLAGS_BASE) -fPIC

ASIO_PATH ?= /usr/include
CXXFLAGS_SHARED += -I$(ASIO_PATH) -DASIO_STANDALONE

APP_NAME = mars_base
APP_SOURCE = mars_base_app.cpp
OUTPUT_DIR = ../../../apps
LIB_DIR = ../../../lib
LIB_NAME = libstreaming.so

TARGET = $(OUTPUT_DIR)/$(APP_NAME).so

all: $(TARGET)

$(TARGET): $(LIB_DIR)/$(LIB_NAME) $(OUTPUT_DIR) $(APP_SOURCE)
	$(CXX) -shared $(CXXFLAGS_SHARED) -o $@ $(APP_SOURCE) \
		-L$(LIB_DIR) -lstreaming \
		-Wl,-rpath,'$$ORIGIN/../lib'
	@echo "Build complete: $@"

$(OUTPUT_DIR):
	mkdir -p $(OUTPUT_DIR)

clean:
	rm -f $(TARGET)
	@echo "Cleaned: $(TARGET)"

$(LIB_DIR)/$(LIB_NAME):
	@echo "ERROR: $(LIB_DIR)/$(LIB_NAME) not found. Run 'make' in root directory first."
	@exit 1

.PHONY: all clean