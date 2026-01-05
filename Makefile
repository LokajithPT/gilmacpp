CXX = g++
CXXFLAGS = -std=c++17 -Wall -Icommon
LDFLAGS = -lssl -lcrypto

# Directories
COMMON_DIR = common
SERVER_DIR = server
CLIENT_DIR = client
BUILD_DIR = build

# Sources
COMMON_SRCS = $(wildcard $(COMMON_DIR)/*.cpp)
SERVER_SRCS = $(wildcard $(SERVER_DIR)/*.cpp)
CLIENT_SRCS = $(wildcard $(CLIENT_DIR)/*.cpp)

# Objects
COMMON_OBJS = $(patsubst $(COMMON_DIR)/%.cpp, $(BUILD_DIR)/common/%.o, $(COMMON_SRCS))
SERVER_OBJS = $(patsubst $(SERVER_DIR)/%.cpp, $(BUILD_DIR)/server/%.o, $(SERVER_SRCS))
CLIENT_OBJS = $(patsubst $(CLIENT_DIR)/%.cpp, $(BUILD_DIR)/client/%.o, $(CLIENT_SRCS))

# Targets
all: $(BUILD_DIR)/gilma-server $(BUILD_DIR)/gilma-client

# Server Binary
$(BUILD_DIR)/gilma-server: $(SERVER_OBJS) $(COMMON_OBJS)
	@mkdir -p $(BUILD_DIR)
	$(CXX) $^ -o $@ $(LDFLAGS)
	@echo "✅ Server built: $@"

# Client Binary
$(BUILD_DIR)/gilma-client: $(CLIENT_OBJS) $(COMMON_OBJS)
	@mkdir -p $(BUILD_DIR)
	$(CXX) $^ -o $@ $(LDFLAGS)
	@echo "✅ Client built: $@"

# Compilation Rules
$(BUILD_DIR)/common/%.o: $(COMMON_DIR)/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -c $< -o $@

$(BUILD_DIR)/server/%.o: $(SERVER_DIR)/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -c $< -o $@

$(BUILD_DIR)/client/%.o: $(CLIENT_DIR)/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -c $< -o $@

clean:
	rm -rf $(BUILD_DIR)
	@echo "🧹 Cleaned build artifacts"

.PHONY: all clean
