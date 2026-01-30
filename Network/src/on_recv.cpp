#include <string>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <stdexcept>
#include <winsock2.h>
#include <vector>

struct Conn {
    std::string acc;
    bool has_len = false;
    uint32_t need = 0;
};

static uint32_t read_u32_and_consume(std::string& acc) {
    uint32_t x = 0;
    std::memcpy(&x, acc.data(), 4);
    acc.erase(0, 4);
    return ntohl(x);
}

void submit(const std::string& msg) {
    std::cout << "MSG: " << msg << "\n";
}

void on_recv(Conn& c, const char* buf, size_t n) {
    c.acc.append(buf, n);
    while(true) {
        if(!c.has_len) {
            if(c.acc.size() < 4) return;
            c.need = read_u32_and_consume(c.acc);
            c.has_len = true;
        }
        if(c.acc.size() < c.need) return;
        std::string msg = c.acc.substr(0, c.need);
        c.acc.erase(0, c.need);
        c.has_len = false;
        c.need = 0;
        submit(msg);
    }
}

int main() {
    Conn c;
    std::string payload = "Hello";
    uint32_t len = (uint32_t)payload.size();
    uint32_t net_len = htonl(len);
    std::vector<char> packet(4 + payload.size());
    std::memcpy(packet.data(), &net_len, 4);
    std::memcpy(packet.data() + 4, payload.data(), payload.size());
    on_recv(c, packet.data(), 6);
    on_recv(c, packet.data() + 6, packet.size() -6);
}