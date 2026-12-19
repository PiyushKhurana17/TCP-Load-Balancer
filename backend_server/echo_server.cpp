// ============================================================
//  Echo Backend Server — For Testing the Load Balancer
//
//  This is a simple TCP server that:
//  1. Listens on a specified port
//  2. Accepts incoming connections
//  3. Echoes back whatever the client sends, prefixed with
//     the server's identity (port number)
//
//  Usage:
//    echo_server.exe <port>
//
//  Example:
//    echo_server.exe 9001
//    echo_server.exe 9002
//    echo_server.exe 9003
//
//  Run 3 instances on different ports to simulate
//  a backend server pool for the load balancer.
// ============================================================

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif

#include <winsock2.h>
#include <windows.h>
#include <iostream>
#include <string>
#include <csignal>
#include <sstream>
#include <ctime>
#include <iomanip>
#include <chrono>

#ifndef ENABLE_VIRTUAL_TERMINAL_PROCESSING
#define ENABLE_VIRTUAL_TERMINAL_PROCESSING 0x0004
#endif

static volatile bool g_running = true;
static int g_port = 0;

void signalHandler(int) {
    g_running = false;
}

std::string getTimestamp() {
    auto now = std::chrono::system_clock::now();
    auto time_t_now = std::chrono::system_clock::to_time_t(now);
    struct tm* tm_now = localtime(&time_t_now);

    std::ostringstream oss;
    oss << std::put_time(tm_now, "%H:%M:%S");
    return oss.str();
}

struct EchoClientContext {
    SOCKET clientSocket;
    std::string clientAddr;
};

// Handle a single client connection
DWORD WINAPI handleClientThread(LPVOID param) {
    EchoClientContext* ctx = (EchoClientContext*)param;
    SOCKET clientSocket = ctx->clientSocket;
    std::string clientAddr = ctx->clientAddr;
    delete ctx;

    std::cout << "[" << getTimestamp() << "] Client connected: " << clientAddr << "\n";

    // Send welcome message identifying this backend
    std::string welcome = "[Backend:" + std::to_string(g_port) +
                          "] Connected! I am echo server on port " +
                          std::to_string(g_port) + "\r\n";
    send(clientSocket, welcome.c_str(), (int)welcome.size(), 0);

    char buffer[4096];
    while (g_running) {
        fd_set readfds;
        FD_ZERO(&readfds);
        FD_SET(clientSocket, &readfds);

        struct timeval timeout;
        timeout.tv_sec = 1;
        timeout.tv_usec = 0;

        int activity = select(0, &readfds, NULL, NULL, &timeout);
        if (activity <= 0) continue;

        int bytesRead = recv(clientSocket, buffer, sizeof(buffer) - 1, 0);
        if (bytesRead <= 0) break;

        buffer[bytesRead] = '\0';

        std::cout << "[" << getTimestamp() << "] "
                  << clientAddr << " -> \"" << std::string(buffer, bytesRead) << "\"\n";

        std::string response = "[Backend:" + std::to_string(g_port) + "] Echo: " +
                               std::string(buffer, bytesRead);
        send(clientSocket, response.c_str(), (int)response.size(), 0);
    }

    closesocket(clientSocket);
    std::cout << "[" << getTimestamp() << "] Client disconnected: " << clientAddr << "\n";
    return 0;
}

int main(int argc, char* argv[]) {
    if (argc < 2) {
        std::cerr << "Usage: echo_server.exe <port>\n";
        std::cerr << "Example: echo_server.exe 9001\n";
        return 1;
    }

    g_port = std::stoi(argv[1]);
    signal(SIGINT, signalHandler);

    // Enable ANSI colors on Windows
    HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
    if (hOut != INVALID_HANDLE_VALUE) {
        DWORD dwMode = 0;
        if (GetConsoleMode(hOut, &dwMode)) {
            dwMode |= ENABLE_VIRTUAL_TERMINAL_PROCESSING;
            SetConsoleMode(hOut, dwMode);
        }
    }

    // Initialize Winsock
    WSADATA wsaData;
    if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
        std::cerr << "WSAStartup failed\n";
        return 1;
    }

    // Create socket
    SOCKET listenSocket = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (listenSocket == INVALID_SOCKET) {
        std::cerr << "Socket creation failed\n";
        WSACleanup();
        return 1;
    }

    // Allow port reuse
    int opt = 1;
    setsockopt(listenSocket, SOL_SOCKET, SO_REUSEADDR, (const char*)&opt, sizeof(opt));

    // Bind
    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons(g_port);

    if (bind(listenSocket, (struct sockaddr*)&addr, sizeof(addr)) == SOCKET_ERROR) {
        std::cerr << "Bind failed on port " << g_port << "\n";
        closesocket(listenSocket);
        WSACleanup();
        return 1;
    }

    // Listen
    if (listen(listenSocket, 10) == SOCKET_ERROR) {
        std::cerr << "Listen failed\n";
        closesocket(listenSocket);
        WSACleanup();
        return 1;
    }

    std::cout << "\033[1;32m";
    std::cout << "+============================================+\n";
    std::cout << "|  Echo Backend Server - Port " << std::setw(5) << g_port
              << "          |\n";
    std::cout << "|  Ready for connections...                  |\n";
    std::cout << "+============================================+\n";
    std::cout << "\033[0m\n";

    // Accept loop
    while (g_running) {
        fd_set readfds;
        FD_ZERO(&readfds);
        FD_SET(listenSocket, &readfds);

        struct timeval timeout;
        timeout.tv_sec = 1;
        timeout.tv_usec = 0;

        int activity = select(0, &readfds, NULL, NULL, &timeout);
        if (activity <= 0) continue;

        struct sockaddr_in clientAddr;
        int addrLen = sizeof(clientAddr);
        SOCKET clientSocket = accept(listenSocket,
                                     (struct sockaddr*)&clientAddr, &addrLen);

        if (clientSocket == INVALID_SOCKET) continue;

        char* ipStr = inet_ntoa(clientAddr.sin_addr);
        std::string clientAddrStr = (ipStr ? std::string(ipStr) : "unknown") + ":" +
                                    std::to_string(ntohs(clientAddr.sin_port));

        EchoClientContext* ctx = new EchoClientContext();
        ctx->clientSocket = clientSocket;
        ctx->clientAddr = clientAddrStr;

        HANDLE hThread = CreateThread(NULL, 0, handleClientThread, ctx, 0, NULL);
        if (hThread != NULL) {
            CloseHandle(hThread);
        } else {
            delete ctx;
            closesocket(clientSocket);
        }
    }

    closesocket(listenSocket);
    WSACleanup();
    std::cout << "\nServer stopped.\n";
    return 0;
}
