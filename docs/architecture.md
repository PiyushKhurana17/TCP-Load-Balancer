# Detailed Architecture Documentation

## System Architecture

This TCP Load Balancer implements a **Layer 4 reverse proxy** pattern. It operates at the Transport Layer (TCP), making it protocol-agnostic — it can balance any TCP-based protocol (HTTP, SMTP, MySQL, custom protocols, etc.)

## Component Diagram

```
┌────────────────────────────────────────────────────────────────────┐
│                        LOAD BALANCER PROCESS                       │
│                                                                    │
│  ┌─────────────────────────────────────────────────────────────┐   │
│  │  MAIN THREAD — Accept Loop                                  │   │
│  │                                                             │   │
│  │  socket() → bind() → listen() → [loop: accept()]           │   │
│  │                          │                                  │   │
│  │                          ▼                                  │   │
│  │                   ┌──────────────┐                          │   │
│  │                   │  New Client  │ ──spawn thread──►        │   │
│  │                   └──────────────┘                          │   │
│  └─────────────────────────────────────────────────────────────┘   │
│                                                                    │
│  ┌─────────────────────────────────────────────────────────────┐   │
│  │  CLIENT HANDLER THREADS (one per connection)                │   │
│  │                                                             │   │
│  │  1. algorithm_->selectBackend()   ← Pick backend            │   │
│  │  2. connectToBackend()            ← TCP connect to backend  │   │
│  │  3. relayData()                   ← Bidirectional relay     │   │
│  │  4. Cleanup (close sockets, update counts)                  │   │
│  └─────────────────────────────────────────────────────────────┘   │
│                                                                    │
│  ┌──────────────────────────┐  ┌──────────────────────────────┐   │
│  │  HEALTH CHECK THREAD     │  │  DASHBOARD THREAD            │   │
│  │                          │  │                              │   │
│  │  Every 3s:               │  │  Every 2s:                   │   │
│  │  For each backend:       │  │  Clear screen                │   │
│  │    TCP probe (connect)   │  │  Render stats                │   │
│  │    Update healthy flag   │  │  Render backend table        │   │
│  │                          │  │  Render recent logs          │   │
│  └──────────────────────────┘  └──────────────────────────────┘   │
└────────────────────────────────────────────────────────────────────┘
```

## Data Flow

### Normal Connection Flow

```
1. Client initiates TCP connection to LB (port 8080)
   Client ──── SYN ────► LB:8080

2. LB accepts connection (3-way handshake completes)
   Client ◄── SYN-ACK ── LB:8080
   Client ──── ACK ────► LB:8080

3. LB algorithm selects Backend (e.g., Backend:9001)

4. LB opens NEW TCP connection to backend
   LB ──── SYN ────► Backend:9001
   LB ◄── SYN-ACK ── Backend:9001
   LB ──── ACK ────► Backend:9001

5. Data relay begins (bidirectional)
   Client ──data──► LB ──data──► Backend
   Client ◄──data── LB ◄──data── Backend

6. Either side closes connection
   Client ──FIN──► LB ──FIN──► Backend
```

### Health Check Flow

```
Every 3 seconds:
  LB ──── SYN ────► Backend:9001
  LB ◄── SYN-ACK ── Backend:9001  → Mark HEALTHY
  LB ──── RST ────► Backend:9001  (close immediately)

  LB ──── SYN ────► Backend:9002
  (timeout, no response)           → Mark UNHEALTHY
```

### Failover Flow

```
Before failure:
  Request 1 → Backend:9001 (RR index 0)
  Request 2 → Backend:9002 (RR index 1)
  Request 3 → Backend:9003 (RR index 2)

Backend:9002 goes down, health check detects it:

After failure:
  Request 4 → Backend:9003 (skips 9002)
  Request 5 → Backend:9001
  Request 6 → Backend:9003

Backend:9002 comes back up:
  Request 7 → Backend:9001
  Request 8 → Backend:9002 (re-added!)
  Request 9 → Backend:9003
```

## Thread Safety Model

```
Shared State:
  ┌──────────────────────────────────┐
  │  Backend::healthy     (atomic)   │ ← written by Health Checker
  │  Backend::activeConns (atomic)   │ ← written by Client Handlers
  │  Logger::logBuffer    (mutex)    │ ← written by all threads
  │  Dashboard::stats     (atomic)   │ ← written by Client Handlers
  └──────────────────────────────────┘

Thread Access Pattern:
  Main Thread:          reads backends (accept loop)
  Client Handlers:      read/write backends (atomic ops)
  Health Check Thread:  writes backend.healthy (atomic)
  Dashboard Thread:     reads all state (atomic/mutex)
```

## Comparison with Real-World Load Balancers

| Feature | Our LB | Nginx | AWS ELB | HAProxy |
|---------|--------|-------|---------|---------|
| Layer | L4 (TCP) | L4/L7 | L4/L7 | L4/L7 |
| Round Robin | ✅ | ✅ | ✅ | ✅ |
| Least Connections | ✅ | ✅ | ✅ | ✅ |
| Health Checks | TCP probe | HTTP/TCP | HTTP/TCP/HTTPS | HTTP/TCP |
| Auto-Recovery | ✅ | ✅ | ✅ | ✅ |
| SSL Termination | ❌ | ✅ | ✅ | ✅ |
| HTTP Routing | ❌ | ✅ | ✅ | ✅ |
| Sticky Sessions | ❌ | ✅ | ✅ | ✅ |

## Socket API Functions Used

| Function | Purpose | Layer |
|----------|---------|-------|
| `socket()` | Create socket descriptor | Transport |
| `bind()` | Bind socket to address:port | Transport |
| `listen()` | Mark socket as passive (server) | Transport |
| `accept()` | Accept incoming connection | Transport |
| `connect()` | Initiate connection to server | Transport |
| `send()` | Send data on connected socket | Transport |
| `recv()` | Receive data from connected socket | Transport |
| `select()` | I/O multiplexing — monitor multiple sockets | Transport |
| `closesocket()` | Close socket descriptor | Transport |
| `setsockopt()` | Configure socket options | Transport |
| `inet_pton()` | Convert IP string to binary | Network |
| `inet_ntop()` | Convert binary IP to string | Network |
| `htons()/ntohs()` | Host-to-network byte order conversion | Network |
