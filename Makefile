# Makefile for TCP Load Balancer
# Compiler: g++ (MinGW-w64) on Windows

CXX = g++
CXXFLAGS = -std=c++14 -Wall -Wextra -O2
LDFLAGS = -lws2_32

# Source files
SRC_DIR = src
BACKEND_DIR = backend_server

LB_SOURCES = $(SRC_DIR)/main.cpp \
             $(SRC_DIR)/load_balancer.cpp \
             $(SRC_DIR)/health_checker.cpp \
             $(SRC_DIR)/algorithms.cpp \
             $(SRC_DIR)/dashboard.cpp \
             $(SRC_DIR)/logger.cpp

ECHO_SOURCES = $(BACKEND_DIR)/echo_server.cpp

# Output binaries
LB_OUT = lb.exe
ECHO_OUT = echo_server.exe

# Default target — build everything
all: $(LB_OUT) $(ECHO_OUT)

# Build the load balancer
$(LB_OUT): $(LB_SOURCES)
	$(CXX) $(CXXFLAGS) -o $@ $^ $(LDFLAGS)
	@echo "[OK] Load Balancer built: $(LB_OUT)"

# Build the echo backend server
$(ECHO_OUT): $(ECHO_SOURCES)
	$(CXX) $(CXXFLAGS) -o $@ $^ $(LDFLAGS)
	@echo "[OK] Echo Server built: $(ECHO_OUT)"

# Clean build artifacts
clean:
	del /f $(LB_OUT) $(ECHO_OUT) 2>nul || true
	@echo "[OK] Cleaned build artifacts"

# Run demo: start 3 backends and the load balancer
demo: all
	@echo "Starting demo... Open separate terminals for each command:"
	@echo "  Terminal 1: echo_server.exe 9001"
	@echo "  Terminal 2: echo_server.exe 9002"
	@echo "  Terminal 3: echo_server.exe 9003"
	@echo "  Terminal 4: lb.exe"
	@echo "  Terminal 5: telnet localhost 8080"

.PHONY: all clean demo
