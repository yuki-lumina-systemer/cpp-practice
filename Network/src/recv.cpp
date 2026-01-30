#include <winsock2.h>
#include <ws2tcpip.h>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <string>
#include <vector>
#include <deque>
#include <unordered_map>
#include <thread>
#include <mutex>
#include <condition_variable>
#include <queue>
#include <future>
#include <functional>
#include <type_traits>
#include <stdexcept>

// ---------------- ThreadPool (minimal) ----------------
class ThreadPool {
public:
    explicit ThreadPool(size_t n) : stop(false) {
        if (n == 0) n = 1;
        for (size_t i = 0; i < n; ++i) {
            workers.emplace_back([this] {
                for (;;) {
                    std::function<void()> job;
                    {
                        std::unique_lock<std::mutex> lk(mtx);
                        cv.wait(lk, [this] { return stop || !tasks.empty(); });
                        if (stop && tasks.empty()) return;
                        job = std::move(tasks.front());
                        tasks.pop();
                    }
                    job();
                }
            });
        }
    }

    ~ThreadPool() {
        {
            std::lock_guard<std::mutex> lk(mtx);
            stop = true;
        }
        cv.notify_all();
        for (auto& t : workers) t.join();
    }

    template<class F>
    auto submit(F&& f) -> std::future<std::invoke_result_t<F>> {
        using R = std::invoke_result_t<F>;
        auto task = std::make_shared<std::packaged_task<R()>>(std::forward<F>(f));
        std::future<R> fut = task->get_future();
        {
            std::lock_guard<std::mutex> lk(mtx);
            tasks.emplace([task]() { (*task)(); });
        }
        cv.notify_one();
        return fut;
    }

private:
    std::vector<std::thread> workers;
    std::queue<std::function<void()>> tasks;
    std::mutex mtx;
    std::condition_variable cv;
    bool stop;
};

// ---------------- Conn: per-connection parsing state ----------------
struct Conn {
    std::string acc;      // unprocessed bytes
    bool has_len = false; // whether length header already read
    uint32_t need = 0;    // payload bytes needed
};

static uint32_t read_u32_and_consume(std::string& acc) {
    uint32_t x = 0;
    std::memcpy(&x, acc.data(), 4);
    acc.erase(0, 4);
    return ntohl(x);
}

// parse stream bytes into complete payload messages
static std::vector<std::string> on_recv(Conn& c, const char* buf, size_t n) {
    std::vector<std::string> out;
    c.acc.append(buf, n);

    constexpr uint32_t MAX_MSG = 1 * 1024 * 1024;  // 1MB
    constexpr size_t   MAX_ACC = 2 * 1024 * 1024;  // 2MB

    while (true) {
        if (!c.has_len) {
            if (c.acc.size() < 4) return out;
            c.need = read_u32_and_consume(c.acc);
            c.has_len = true;

            if (c.need > MAX_MSG) throw std::runtime_error("message too large");
        }

        if (c.acc.size() < c.need) {
            if (c.acc.size() > MAX_ACC) throw std::runtime_error("accumulator too large");
            return out;
        }

        std::string msg = c.acc.substr(0, c.need);
        c.acc.erase(0, c.need);

        c.has_len = false;
        c.need = 0;

        out.push_back(std::move(msg));
    }
}

// ---------------- Outbox for partial send ----------------
struct OutMsg {
    SOCKET cs;
    std::string data; // full bytes to send (including length header)
    size_t offset = 0;
};

static SOCKET make_listen_socket(uint16_t port) {
    SOCKET ls = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (ls == INVALID_SOCKET) throw std::runtime_error("socket() failed");

    BOOL yes = TRUE;
    setsockopt(ls, SOL_SOCKET, SO_REUSEADDR, (const char*)&yes, sizeof(yes));

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons(port);

    if (bind(ls, (sockaddr*)&addr, sizeof(addr)) == SOCKET_ERROR) {
        closesocket(ls);
        throw std::runtime_error("bind() failed");
    }
    if (listen(ls, SOMAXCONN) == SOCKET_ERROR) {
        closesocket(ls);
        throw std::runtime_error("listen() failed");
    }
    return ls;
}

static void remove_outbox_for_socket(std::deque<OutMsg>& outbox, SOCKET cs) {
    for (auto it = outbox.begin(); it != outbox.end(); ) {
        if (it->cs == cs) it = outbox.erase(it);
        else ++it;
    }
}

int main() {
    WSADATA wsa{};
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        std::cerr << "WSAStartup failed\n";
        return 1;
    }

    uint16_t port = 12345;
    SOCKET listen_sock = INVALID_SOCKET;

    try {
        listen_sock = make_listen_socket(port);
        std::cout << "Listening on port " << port << "...\n";

        std::unordered_map<SOCKET, Conn> conns;
        std::deque<OutMsg> outbox;
        std::mutex out_mtx;

        // ThreadPool: processing lane
        size_t nth = (size_t)std::thread::hardware_concurrency();
        if (nth == 0) nth = 4;
        ThreadPool pool(nth);

        while (true) {
            fd_set rfds, wfds;
            FD_ZERO(&rfds);
            FD_ZERO(&wfds);

            FD_SET(listen_sock, &rfds);

            for (auto& [cs, _] : conns) {
                FD_SET(cs, &rfds);
            }

            // writefds: only sockets that currently have pending sends
            {
                std::lock_guard<std::mutex> lk(out_mtx);
                for (auto& m : outbox) {
                    FD_SET(m.cs, &wfds);
                }
            }

            timeval tv;
            tv.tv_sec = 0;
            tv.tv_usec = 100 * 1000; // 100ms
            int r = select(0, &rfds, &wfds, nullptr, &tv);
            if (r <= 0) continue;


            // accept
            if (FD_ISSET(listen_sock, &rfds)) {
                SOCKET cs = accept(listen_sock, nullptr, nullptr);
                if (cs != INVALID_SOCKET) {
                    conns[cs] = Conn{};
                    std::cout << "Accepted: " << (uint64_t)cs << "\n";
                }
            }

            // recv
            for (auto it = conns.begin(); it != conns.end(); ) {
                SOCKET cs = it->first;
                Conn& c = it->second;

                if (!FD_ISSET(cs, &rfds)) { ++it; continue; }

                char buf[4096];
                int n = recv(cs, buf, sizeof(buf), 0);
                std::cout << "cs=" << (uint64_t)cs << " recv n=" << n << "\n";
                if (n < 0) {
                    std::cout << "recv err=" << WSAGetLastError() << "\n";
                }

                if (n > 0) {
                    try {
                        auto msgs = on_recv(c, buf, (size_t)n);

                        // I/O thread: only submit work
                        for (auto& msg : msgs) {
                            pool.submit([msg, cs, &outbox, &out_mtx]() {
                                uint32_t net_len = htonl((uint32_t)msg.size());

                                std::string reply;
                                reply.resize(4);
                                std::memcpy(reply.data(), &net_len, 4);
                                reply += msg;

                                {
                                    std::lock_guard<std::mutex> lk(out_mtx);
                                    outbox.push_back(OutMsg{cs, std::move(reply), 0});
                                    std::cout << "queued bytes=" << outbox.back().data.size()
                                              << " cs=" << (uint64_t)cs << "\n";
                                }
                            });
                        }

                        ++it;
                    } catch (const std::exception& e) {
                        std::cerr << "Protocol error on cs=" << (uint64_t)cs
                                  << " : " << e.what() << "\n";
                        closesocket(cs);
                        it = conns.erase(it);

                        std::lock_guard<std::mutex> lk(out_mtx);
                        remove_outbox_for_socket(outbox, cs);
                    }
                } else {
                    // peer closed (n==0) or error (n<0)
                    closesocket(cs);
                    it = conns.erase(it);

                    std::lock_guard<std::mutex> lk(out_mtx);
                    remove_outbox_for_socket(outbox, cs);
                }
            }

            // send pending outbox (partial send)
            {
                std::lock_guard<std::mutex> lk(out_mtx);

                for (auto it = outbox.begin(); it != outbox.end(); ) {
                    OutMsg& m = *it;

                    if (!FD_ISSET(m.cs, &wfds)) { ++it; continue; }

                    int remaining = (int)(m.data.size() - m.offset);
                    if (remaining <= 0) {
                        it = outbox.erase(it);
                        continue;
                    }

                    int sent = send(m.cs, m.data.data() + m.offset, remaining, 0);

                    if (sent > 0) {
                        m.offset += (size_t)sent;

                        std::cout << "sent=" << sent
                                  << " cs=" << (uint64_t)m.cs
                                  << " offset=" << m.offset << "/" << m.data.size()
                                  << "\n";

                        if (m.offset == m.data.size()) {
                            it = outbox.erase(it);
                        } else {
                            ++it;
                        }
                    } else {
                        // Error: close and cleanup
                        SOCKET cs = m.cs;
                        int e = WSAGetLastError();
                        std::cout << "send err=" << e << " cs=" << (uint64_t)cs << "\n";

                        closesocket(cs);
                        conns.erase(cs);
                        it = outbox.erase(it);
                        remove_outbox_for_socket(outbox, cs);
                    }
                }
            }
        }

    } catch (const std::exception& e) {
        std::cerr << "Fatal: " << e.what() << "\n";
        if (listen_sock != INVALID_SOCKET) closesocket(listen_sock);
        WSACleanup();
        return 1;
    }

    // unreachable
    closesocket(listen_sock);
    WSACleanup();
    return 0;
}
