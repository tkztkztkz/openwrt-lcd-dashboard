CXX ?= g++
CPPFLAGS ?= -Isrc
CXXFLAGS ?= -std=c++20 -O2 -g -Wall -Wextra -Wpedantic -Wshadow
LDFLAGS ?=

# The msm8916 firmware target is aarch64/musl.  A fully static binary can
# replace /usr/sbin/lcd-dashboard without installing libstdc++ on the device.
CROSS_CXX ?= aarch64-linux-musl-g++
CROSS_BUILD_DIR := build-aarch64
CROSS_CXXFLAGS ?= -std=c++20 -Os -ffunction-sections -fdata-sections \
                  -Wall -Wextra -Wpedantic -Wshadow -static -no-pie \
                  -Wl,--gc-sections -s

ifeq ($(SANITIZE),1)
CXXFLAGS += -fsanitize=address,undefined -fno-omit-frame-pointer
LDFLAGS += -fsanitize=address,undefined
endif

BUILD_DIR := build
APP := $(BUILD_DIR)/lcd-dashboard-preview
TEST := $(BUILD_DIR)/lcd_tests

LIB_SOURCES := src/canvas.cpp src/renderer.cpp src/font.cpp src/lcd_state.cpp \
               src/lcd_config.cpp src/lcd_dashboard.cpp src/bmp.cpp
LIB_OBJECTS := $(LIB_SOURCES:src/%.cpp=$(BUILD_DIR)/%.o)
APP_OBJECTS := $(LIB_OBJECTS) $(BUILD_DIR)/lcd_main.o
TEST_OBJECTS := $(LIB_OBJECTS) $(BUILD_DIR)/test_lcd.o
CROSS_SOURCES := $(LIB_SOURCES) src/lcd_main.cpp

.PHONY: all lcd test samples device clean

all: $(APP)

lcd: $(APP)

$(APP): $(APP_OBJECTS)
	$(CXX) $(CXXFLAGS) $(APP_OBJECTS) $(LDFLAGS) -o $@

$(TEST): $(TEST_OBJECTS)
	$(CXX) $(CXXFLAGS) $(TEST_OBJECTS) $(LDFLAGS) -o $@

$(BUILD_DIR)/%.o: src/%.cpp
	@mkdir -p $(BUILD_DIR)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -MMD -MP -c $< -o $@

$(BUILD_DIR)/test_lcd.o: tests/test_lcd.cpp
	@mkdir -p $(BUILD_DIR)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -MMD -MP -c $< -o $@

test: $(TEST)
	./$(TEST)

samples: $(APP)
	./tools/generate_lcd_samples.sh

# Build the device binary with the static aarch64/musl toolchain.
device:
	@mkdir -p $(CROSS_BUILD_DIR)
	$(CROSS_CXX) $(CROSS_CXXFLAGS) $(CPPFLAGS) $(CROSS_SOURCES) \
		-o $(CROSS_BUILD_DIR)/lcd-dashboard
	file $(CROSS_BUILD_DIR)/lcd-dashboard

clean:
	rm -rf $(BUILD_DIR) $(CROSS_BUILD_DIR)

-include $(wildcard $(BUILD_DIR)/*.d)
