// ============================================================
//  Test Client Simulator
//  Demonstrates load balancing and failover by sending
//  multiple sequential or concurrent TCP requests to the Load Balancer.
// ============================================================

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif

#include <winsock2.h>
#include <windows.h>
#include <iostream>
#include <string>
#include <vector>


void sendRequest(int clientId, const std::string& host, int port, const std::string& message) {
    SOCKET sock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (sock == INVALID_SOCKET) {
        std::cerr << "[Client " << clientId << "] Socket creation failed\n";
        return;
    }

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);
    addr.sin_addr.s_addr = inet_addr(host.c_str());

    if (connect(sock, (struct sockaddr*)&addr, sizeof(addr)) == SOCKET_ERROR) {
        std::cerr << "[Client " << clientId << "] Failed to connect to LB at "
                  << host << ":" << port << "\n";
        closesocket(sock);
        return;
    }

    // Read initial welcome banner from backend
    char buffer[1024];
    int bytes = recv(sock, buffer, sizeof(buffer) - 1, 0);
    if (bytes > 0) {
        buffer[bytes] = '\0';
        std::cout << "[Client " << clientId << " Initial] " << buffer;
    }

    // Send payload
    std::string toSend = message + "\n";
    send(sock, toSend.c_str(), (int)toSend.length(), 0);

    // Read echo response
    bytes = recv(sock, buffer, sizeof(buffer) - 1, 0);
    if (bytes > 0) {
        buffer[bytes] = '\0';
        std::cout << "[Client " << clientId << " Received] " << buffer;
    }

    closesocket(sock);
}

int main(int argc, char* argv[]) {
    std::string host = "127.0.0.1";
    int port = 8080;
    int count = 6;

    if (argc >= 2) count = std::stoi(argv[1]);
    if (argc >= 3) port = std::stoi(argv[2]);

    WSADATA wsa;
    WSAStartup(MAKEWORD(2, 2), &wsa);

    std::cout << "====================================================\n";
    std::cout << "  TCP Load Balancer Test Client Simulator\n";
    std::cout << "  Sending " << count << " requests to " << host << ":" << port << "\n";
    std::cout << "====================================================\n\n";

    for (int i = 1; i <= count; ++i) {
        std::cout << "--> Sending Request #" << i << "...\n";
        sendRequest(i, host, port, "Hello from Client " + std::to_string(i));
        Sleep(600); // Wait 600ms between requests
    }

    WSACleanup();
    std::cout << "\nTest complete. Press Enter to exit...";
    std::cin.get();
    return 0;
}
