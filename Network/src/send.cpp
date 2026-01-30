#include <winsock2.h>
#include <ws2tcpip.h>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <string>
#include <vector>

static bool send_all(SOCKET s, const char* p, int len) {
    int off = 0;
    while (off < len) {
        int n = send(s, p + off, len - off, 0);
        if (n <= 0) return false;
        off += n;
    }
    return true;
}

static bool recv_all(SOCKET s, char* p, int len) {
    int off = 0;
    while (off < len) {
        int n = recv(s, p + off, len - off, 0);
        if (n <= 0) return false;
        off += n;
    }
    return true;
}

int main() {
    WSADATA wsa{};
    if (WSAStartup(MAKEWORD(2,2), &wsa) != 0) {
        std::cerr << "WSAStartup failed\n";
        return 1;
    }

    SOCKET cs = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (cs == INVALID_SOCKET) {
        std::cerr << "socket failed\n";
        WSACleanup();
        return 1;
    }

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(12345);
    inet_pton(AF_INET, "127.0.0.1", &addr.sin_addr);

    if (connect(cs, (sockaddr*)&addr, sizeof(addr)) == SOCKET_ERROR) {
        std::cerr << "connect failed\n";
        closesocket(cs);
        WSACleanup();
        return 1;
    }

    std::string payload = "Hello";
    uint32_t net_len = htonl((uint32_t)payload.size());

    std::vector<char> packet(4 + payload.size());
    std::memcpy(packet.data(), &net_len, 4);
    std::memcpy(packet.data() + 4, payload.data(), (int)payload.size());

    if (!send_all(cs, packet.data(), (int)packet.size())) {
        std::cerr << "send failed\n";
        closesocket(cs);
        WSACleanup();
        return 1;
    }

    // receive echo: [len][payload]
    uint32_t rlen_net = 0;
    if (!recv_all(cs, (char*)&rlen_net, 4)) {
        std::cerr << "recv header failed\n";
        closesocket(cs);
        WSACleanup();
        return 1;
    }

    uint32_t rlen = ntohl(rlen_net);
    std::string reply(rlen, '\0');
    if (!recv_all(cs, reply.data(), (int)rlen)) {
        std::cerr << "recv body failed\n";
        closesocket(cs);
        WSACleanup();
        return 1;
    }

    std::cout << "reply = " << reply << "\n";

    closesocket(cs);
    WSACleanup();
    return 0;
}
