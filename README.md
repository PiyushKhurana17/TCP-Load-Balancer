# 🔀 Layer 4 TCP Load Balancer with Health-Check Heartbeats

> A custom reverse-proxy load balancer built in C++ using Winsock2 that listens on a configurable port, accepts incoming TCP connections, and distributes them across a pool of backend server instances.

---

## 📋 Table of Contents

- [Architecture Overview](#architecture-overview)
- [Key Features](#key-features)
- [CN Concepts Demonstrated](#cn-concepts-demonstrated)
- [Project Structure](#project-structure)
- [Build & Run Instructions](#build--run-instructions)
- [Configuration](#configuration)
- [Load Balancing Algorithms](#load-balancing-algorithms)
- [Health Check Mechanism](#health-check-mechanism)
- [Demo Guide](#demo-guide)

---

## 🏗️ Architecture Overview

```
                    ┌─────────────────────────────────────┐
                    │         TCP LOAD BALANCER            │
                    │                                     │
  Client A ──TCP──► │  ┌─────────┐    ┌──────────────┐   │ ──TCP──► Backend Server 1 (port 9001)
  Client B ──TCP──► │  │ Listener │───►│ LB Algorithm │   │ ──TCP──► Backend Server 2 (port 9002)
  Client C ──TCP──► │  │ (port    │    │ (RR / LC)    │   │ ──TCP──► Backend Server 3 (port 9003)
                    │  │  8080)   │    └──────────────┘   │
                    │  └─────────┘                        │
                    │                                     │
                    │  ┌──────────────────────────────┐   │
                    │  │  Health Check Thread (3s)     │   │
                    │  │  TCP probe → mark UP/DOWN    │   │
                    │  └──────────────────────────────┘   │
                    │                                     │
                    │  ┌──────────────────────────────┐   │
                    │  │  Stats Dashboard Thread       │   │
                    │  │  Live terminal UI refresh     │   │
                    │  └──────────────────────────────┘   │
                    └─────────────────────────────────────┘
```

## ✨ Key Features

| Feature | Description |
|---------|-------------|
| **Round Robin** | Cycles through healthy backends sequentially |
| **Least Connections** | Routes to the backend with fewest active connections |
| **Health Check Heartbeats** | Background thread probes backends via TCP every 3 seconds |
| **Auto-Recovery** | Backends automatically re-added when they come back online |
| **Fault Tolerance** | Unhealthy servers removed from pool; traffic rerouted instantly |
| **Connection Forwarding** | Full TCP bidirectional data relay (Layer 4 proxy) |
| **Live Dashboard** | Real-time terminal UI showing stats, backend health, active connections |
| **Thread-Safe Design** | Mutex-protected shared state for concurrent operations |
| **Graceful Shutdown** | Clean socket closure and thread joining on Ctrl+C |

## 🌐 CN Concepts Demonstrated

### 1. **Socket Programming (TCP)**
- Server socket: `socket()` → `bind()` → `listen()` → `accept()`
- Client socket: `socket()` → `connect()`
- Full-duplex data transfer using `send()` and `recv()`

### 2. **Connection Forwarding / Reverse Proxy**
- The load balancer acts as a **reverse proxy**: clients connect to the LB, which opens a separate TCP connection to the chosen backend and relays data bidirectionally.
- This is the same mechanism used by **Nginx**, **HAProxy**, and **AWS ELB**.

### 3. **Load Balancing Algorithms**
- **Round Robin**: Fair distribution by cycling through backends (used by DNS round-robin, basic Nginx config)
- **Least Connections**: Intelligent routing based on current load (used by AWS ALB, Nginx upstream)

### 4. **Health Check Probes**
- Periodic TCP SYN probes (heartbeats) to detect backend failures
- Implements a **dead/alive state machine** for each backend
- Simulates the health check mechanism of cloud load balancers (AWS ELB health checks)

### 5. **Fault Tolerance & High Availability**
- Automatic failover when backends go down
- Automatic recovery when backends come back up
- No client-visible disruption for new connections

### 6. **Connection Multiplexing**
- Multiple concurrent client connections handled via **multi-threading**
- Each client-backend pair runs in its own forwarding thread

### 7. **Transport Layer (Layer 4) Operations**
- Operates at the TCP layer — no HTTP parsing needed
- Protocol-agnostic: works with HTTP, custom protocols, raw TCP streams

## 📁 Project Structure

```
TCP-Load-Balancer/
├── README.md                 # Project documentation
├── Makefile                  # Build automation
├── start_demo.bat            # Launch full demo (backends + LB)
├── start_server_2.bat        # Start secondary echo server
├── run_test.bat              # Run automated test client
├── src/
│   ├── main.cpp              # Entry point & CLI arg parsing
│   ├── load_balancer.h       # LoadBalancer class declaration
│   ├── load_balancer.cpp     # Core LB logic: accept, forward, relay
│   ├── health_checker.h      # HealthChecker class declaration
│   ├── health_checker.cpp    # Background health check thread
│   ├── backend.h             # Backend server representation
│   ├── algorithms.h          # LB algorithm declarations
│   ├── algorithms.cpp        # Round Robin & Least Connections impl
│   ├── dashboard.h           # Live terminal dashboard declaration
│   ├── dashboard.cpp         # Stats display and refresh logic
│   ├── logger.h              # Thread-safe logging utility
│   └── logger.cpp            # Logger implementation
├── backend_server/
│   ├── echo_server.cpp       # Simple echo backend for testing
│   └── test_client.cpp       # Automated test client
└── docs/
    ├── architecture.md       # Detailed architecture documentation
    └── review_guide.md       # Project review & viva guide
```

## 🔨 Build & Run Instructions

### Prerequisites
- **Windows 10/11** with **g++ (MinGW-w64)** installed
- Or **Visual Studio** with C++ workload

### Build with g++ (MinGW)

```bash
# Build using Makefile (recommended)
make

# Or compile manually:
# Build the load balancer
g++ -std=c++14 -Wall -Wextra -O2 -o lb.exe src/main.cpp src/load_balancer.cpp src/health_checker.cpp src/algorithms.cpp src/dashboard.cpp src/logger.cpp -lws2_32

# Build the test echo server
g++ -std=c++14 -Wall -Wextra -O2 -o echo_server.exe backend_server/echo_server.cpp -lws2_32

# Build the test client
g++ -std=c++14 -Wall -Wextra -O2 -o test_client.exe backend_server/test_client.cpp -lws2_32
```

### Quick Start (Batch Scripts)

```bash
# Launch the demo (backends + load balancer)
start_demo.bat

# Run the test script
run_test.bat
```

### Run

```bash
# Terminal 1, 2, 3 — Start 3 backend echo servers
echo_server.exe 9001
echo_server.exe 9002
echo_server.exe 9003

# Terminal 4 — Start the Load Balancer (defaults: port 8080, round-robin)
lb.exe

# Or with options:
lb.exe --port 8080 --algorithm lc    # Use Least Connections

# Terminal 5 — Connect as a client
# Using telnet, ncat, or any TCP client:
telnet localhost 8080
```

## ⚙️ Configuration

| Flag | Default | Description |
|------|---------|-------------|
| `--port` | `8080` | Port the load balancer listens on |
| `--algorithm` | `rr` | Load balancing algorithm: `rr` (Round Robin) or `lc` (Least Connections) |
| `--health-interval` | `3` | Health check interval in seconds |
| `--backends` | `127.0.0.1:9001,127.0.0.1:9002,127.0.0.1:9003` | Comma-separated backend addresses |
| `--help`, `-h` | — | Display usage and CLI options |

## 🔄 Load Balancing Algorithms

### Round Robin
```
Request 1 → Backend 1
Request 2 → Backend 2
Request 3 → Backend 3
Request 4 → Backend 1  (cycles back)
...
```
Skips unhealthy backends automatically.

### Least Connections
```
Backend 1: 5 active connections
Backend 2: 2 active connections  ← next request goes here
Backend 3: 4 active connections
```
Routes new connections to the backend with the fewest active connections.

## 💓 Health Check Mechanism

```
Every 3 seconds:
  For each backend:
    1. Create TCP socket
    2. Attempt connect() to backend
    3. If connect succeeds → mark HEALTHY
    4. If connect fails    → mark UNHEALTHY
    5. Close probe socket
```

- Unhealthy backends are **excluded** from the load balancing pool
- When a backend recovers, it is **automatically re-added**
- All state changes are logged with timestamps

## 🎮 Demo Guide

### Basic Demo
1. Start 3 backend echo servers
2. Start the load balancer
3. Connect multiple clients via telnet
4. Observe round-robin distribution in the dashboard

### Fault Tolerance Demo
1. While clients are connected, kill one backend server (Ctrl+C)
2. Observe the health checker detecting the failure (within 3 seconds)
3. New connections are routed only to healthy backends
4. Restart the killed backend
5. Observe automatic recovery in the dashboard

### Algorithm Comparison Demo
1. Run with `--algorithm rr` and observe even distribution
2. Restart with `--algorithm lc` and observe load-aware routing

---

## 👥 Contributors

- Built as a Computer Networks Mini Project

## 📚 References

- Beej's Guide to Network Programming
- TCP/IP Illustrated, Volume 1 — W. Richard Stevens
- Nginx Load Balancing Documentation
- AWS Elastic Load Balancing Documentation
