# Makefile for Linux IoT System

CC = gcc
CFLAGS = -Wall -Wextra -g -pthread -I./include
LDFLAGS = -pthread

# Directories
SRC_DIR = src
BUILD_DIR = build
COMMON_DIR = $(SRC_DIR)/common
SENSOR_DIR = $(SRC_DIR)/sensor
FERTILIZER_DIR = $(SRC_DIR)/fertilizer
CONTROLLER_DIR = $(SRC_DIR)/controller

# Common object files
COMMON_OBJS = $(BUILD_DIR)/stream_processing.o $(BUILD_DIR)/auth_helper.o

# Target executables
SENSOR_BIN = $(BUILD_DIR)/sensor
FERTILIZER_BIN = $(BUILD_DIR)/fertilizer
CONTROLLER_BIN = $(BUILD_DIR)/controller

.PHONY: all clean sensor fertilizer controller

all: $(SENSOR_BIN) $(FERTILIZER_BIN) $(CONTROLLER_BIN)
	@echo "Build complete!"
	@echo "Run: ./$(SENSOR_BIN)"
	@echo "Run: ./$(FERTILIZER_BIN)"
	@echo "Run: ./$(CONTROLLER_BIN)"

# Create build directory
$(BUILD_DIR):
	mkdir -p $(BUILD_DIR)

# Common modules
$(BUILD_DIR)/stream_processing.o: $(COMMON_DIR)/stream_processing.c | $(BUILD_DIR)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD_DIR)/auth_helper.o: $(COMMON_DIR)/auth_helper.c | $(BUILD_DIR)
	$(CC) $(CFLAGS) -c $< -o $@

# Sensor
$(BUILD_DIR)/sensor_main.o: $(SENSOR_DIR)/sensor_main.c | $(BUILD_DIR)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD_DIR)/sensor_handler.o: $(SENSOR_DIR)/sensor_handler.c | $(BUILD_DIR)
	$(CC) $(CFLAGS) -c $< -o $@

$(SENSOR_BIN): $(BUILD_DIR)/sensor_main.o $(BUILD_DIR)/sensor_handler.o $(COMMON_OBJS)
	$(CC) $(CFLAGS) $^ -o $@ $(LDFLAGS)

sensor: $(SENSOR_BIN)

# Fertilizer
$(BUILD_DIR)/fertilizer_main.o: $(FERTILIZER_DIR)/fertilizer_main.c | $(BUILD_DIR)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD_DIR)/fertilizer_handler.o: $(FERTILIZER_DIR)/fertilizer_handler.c | $(BUILD_DIR)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD_DIR)/auto_fertilizer.o: $(FERTILIZER_DIR)/auto_fertilizer.c | $(BUILD_DIR)
	$(CC) $(CFLAGS) -c $< -o $@

$(FERTILIZER_BIN): $(BUILD_DIR)/fertilizer_main.o $(BUILD_DIR)/fertilizer_handler.o $(BUILD_DIR)/auto_fertilizer.o $(COMMON_OBJS)
	$(CC) $(CFLAGS) $^ -o $@ $(LDFLAGS)

fertilizer: $(FERTILIZER_BIN)

# Controller
$(BUILD_DIR)/controller_main.o: $(CONTROLLER_DIR)/controller_main.c | $(BUILD_DIR)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD_DIR)/network_scanner.o: $(CONTROLLER_DIR)/network_scanner.c | $(BUILD_DIR)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD_DIR)/data_collector.o: $(CONTROLLER_DIR)/data_collector.c | $(BUILD_DIR)
	$(CC) $(CFLAGS) -c $< -o $@

$(CONTROLLER_BIN): $(BUILD_DIR)/controller_main.o $(BUILD_DIR)/network_scanner.o $(BUILD_DIR)/data_collector.o $(COMMON_OBJS)
	$(CC) $(CFLAGS) $^ -o $@ $(LDFLAGS)

controller: $(CONTROLLER_BIN)

# Clean
clean:
	rm -rf $(BUILD_DIR)
	@echo "Clean complete!"

# Help
help:
	@echo "Linux IoT System Makefile"
	@echo ""
	@echo "Targets:"
	@echo "  all         - Build all components (sensor, fertilizer, controller)"
	@echo "  sensor      - Build sensor only"
	@echo "  fertilizer  - Build fertilizer only"
	@echo "  controller  - Build controller only"
	@echo "  clean       - Remove all build files"
	@echo "  help        - Show this help message"
	@echo ""
	@echo "Usage:"
	@echo "  make            # Build all"
	@echo "  make sensor     # Build sensor only"
	@echo "  make clean      # Clean build files"
