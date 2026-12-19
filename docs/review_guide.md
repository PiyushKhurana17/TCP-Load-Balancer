# 🎓 Partial Review Presentation & Viva Guide

**Project Title:** Layer 4 TCP Load Balancer with Health-Check Heartbeats  
**Domain:** Computer Networks / Systems Engineering  
**Language & Tech:** C++, Winsock2, Win32 Multi-Threading  

---

## 1. Project Synopsis (1-Minute Elevator Pitch)

> *"Our project is a custom Layer-4 TCP reverse proxy and load balancer built from scratch in C++ using Winsock. It accepts client connections on a single public port (8080) and intelligently routes raw TCP traffic across a pool of backend server instances using algorithms such as Round Robin and Least Connections.*  
> *It features an autonomous background heartbeat thread that actively probes backend health using TCP SYN handshakes every 3 seconds. When a server crashes, it is automatically removed from the routing pool within 3 seconds, and seamlessly re-added upon recovery without dropping incoming connections.*  
> *It also features a live CLI dashboard displaying real-time metrics, connection counts, and backend health status."*

---

## 2. Why is this project unique for Computer Networks?

1. **Protocol Agnostic (Layer 4 vs Layer 7):** Unlike HTTP-only proxies, this balancer operates at the Transport Layer (Layer 4). It inspects only IP addresses and TCP port numbers, making it capable of balancing **any** TCP application (HTTP, SSH, MySQL, Redis, custom binary protocols).
2. **Infrastructure Simulation:** It models how production infrastructure like **AWS Network Load Balancer (NLB)**, **Nginx Stream module**, and **HAProxy** manage traffic at hyperscale.
3. **No Heavy Third-Party Libraries:** Sockets, I/O multiplexing (`select()`), thread management, and health probing are implemented using native OS socket APIs.

---

## 3. Key Computer Networking (CN) Concepts Demonstrated

| CN Concept | Where It's Implemented in Code | Explanation |
| :--- | :--- | :--- |
| **TCP 3-Way Handshake** | `src/load_balancer.cpp` (`listen`, `accept`) | Server listens with passive socket; incoming SYN triggers handshake; `accept()` creates new active socket. |
| **Socket Multiplexing (`select`)** | `src/load_balancer.cpp` (`relayData()`) | Simultaneously monitors both client socket and backend socket for read activity without blocking. |
| **Reverse Proxy Pattern** | `src/load_balancer.cpp` (`handleClient()`) | Client communicates only with LB; LB opens secondary TCP connection to backend and forwards bytes bidirectionally. |
| **Active Health Probes (Heartbeats)** | `src/health_checker.cpp` (`probeBackend()`) | Periodic non-blocking TCP connect attempts (SYN/SYN-ACK) to confirm availability. |
| **Fault Tolerance & Auto-Failover** | `src/health_checker.cpp` & `src/algorithms.cpp` | Dynamic routing table adjusts pool membership without requiring load balancer restart. |
| **Load Balancing Algorithms** | `src/algorithms.cpp` | Round Robin (deterministic time slicing) and Least Connections (greedy load minimizing). |

---

## 4. Live Demo Flow for Reviewers (Guaranteed to Impress)

### Step 1: Start the cluster
Double-click `start_demo.bat` (or run it from cmd/terminal):
- Window 1: Backend Server 1 listening on port 9001
- Window 2: Backend Server 2 listening on port 9002
- Window 3: Backend Server 3 listening on port 9003
- Window 4: Load Balancer Dashboard listening on port 8080 (showing 3/3 Healthy)

### Step 2: Show Round Robin Distribution
Run `run_test.bat` (or `test_client.exe 9 8080`):
- Point out the response output:
  - Request 1 -> answered by Backend:9001
  - Request 2 -> answered by Backend:9002
  - Request 3 -> answered by Backend:9003
  - Request 4 -> answered by Backend:9001 (cycles back!)
- Point out the Load Balancer dashboard: Total Connections count increases, and connection bars reflect activity.

### Step 3: Demonstrate Fault Tolerance & Heartbeat Detection
- Go to the window of **Backend 2 (port 9002)** and press `Ctrl+C` to kill it.
- Look at the Load Balancer Dashboard:
  - Within 3 seconds, the health check fires.
  - Port 9002 transitions to **`[ DOWN ]`** in red!
  - Health check failure count increments.
- Run `run_test.bat` again:
  - Requests are distributed **only** between 9001 and 9003.
  - No connection attempts hang or fail for the client!

### Step 4: Demonstrate Auto-Recovery
- Re-open Backend 2 (`echo_server.exe 9002`).
- Within 3 seconds, the dashboard turns Backend 2 to **`[HEALTHY]`** in green!
- Run `run_test.bat` again:
  - Backend 2 is immediately included back into the Round Robin rotation.

---

## 5. Potential Viva / Review Questions & Model Answers

### Q1: What is the difference between a Layer 4 and Layer 7 load balancer?
**Answer:**
> *"A Layer 4 load balancer operates at the transport layer (TCP/UDP). It makes routing decisions purely based on IP addresses and TCP port numbers without inspecting or parsing the application payload. A Layer 7 load balancer operates at the application layer and can inspect HTTP headers, URLs, cookies, or SSL certificates to route traffic. Layer 4 load balancers offer higher throughput and lower CPU overhead because they do not have to parse packet payloads."*

### Q2: How does the health check know if a backend is down?
**Answer:**
> *"The health checker thread wakes up every 3 seconds and initiates an asynchronous, non-blocking TCP `connect()` to each registered backend address. It waits up to 2 seconds using the `select()` system call for socket writability. If the backend sends back a `SYN-ACK` completing the handshake, it is marked healthy. If the connection times out or the OS receives an immediate `RST` (connection refused), the backend is marked unhealthy and temporarily taken out of routing."*

### Q3: Why did you use `select()` instead of plain blocking sockets in `relayData()`?
**Answer:**
> *"A TCP proxy must transfer data in both directions simultaneously: Client-to-Backend and Backend-to-Client. If we used a blocking `recv()` on the client socket, the thread would freeze waiting for client input and would never be able to relay backend responses back to the client. `select()` allows a single thread to wait on multiple file descriptors simultaneously and wakes up as soon as either socket has data ready to read."*

### Q4: How are race conditions prevented when multiple clients connect at the same time?
**Answer:**
> *"State variables like backend health and active connection counts use atomic operations (Windows Interlocked APIs: `InterlockedIncrement`, `InterlockedDecrement`, and `InterlockedExchange`). The logging mechanism uses a Critical Section (`CRITICAL_SECTION`) to ensure log messages don't interleave when multiple worker threads log events simultaneously."*

### Q5: What happens if all backend servers crash?
**Answer:**
> *"The algorithm searches the backend pool and finds no healthy servers (`selectBackend()` returns `NULL`). The load balancer catches this condition, gracefully responds to the client with an `ERROR: No healthy backends available\r\n` message, and closes the connection rather than crashing or hanging."*
