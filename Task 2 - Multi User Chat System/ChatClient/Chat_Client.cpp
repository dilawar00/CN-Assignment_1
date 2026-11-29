#include <atomic>
#include <cstdlib>
#include <iostream>
#include <mutex>
#include <string>
#include <thread>
#include "net.hpp"

static std::mutex g_out_mutex;
static std::atomic<bool> g_quitting{ false };

static void receiver(socket_t s) {
    std::string buf;
    char tmp[1024];

    for (;;) {
        long long n = net::recv_some(s, tmp, sizeof tmp);
        if (n <= 0) break;

        buf.append(tmp, static_cast<size_t>(n));
        size_t pos;
        while ((pos = buf.find('\n')) != std::string::npos) { // whole lines only
            std::string line = buf.substr(0, pos);
            buf.erase(0, pos + 1);
            if (!line.empty() && line.back() == '\r') line.pop_back();

            std::lock_guard<std::mutex> lock(g_out_mutex);
            std::cout << line << std::endl;
        }
    }

    if (!g_quitting) { // the server closed the connection
        {
            std::lock_guard<std::mutex> lock(g_out_mutex);
            std::cout << "Disconnected from server." << std::endl;
        }
        std::_Exit(0); // main thread waits for the keyboard
    }
}

int main(int argc, char** argv) {
    const char* host = (argc > 1) ? argv[1] : "127.0.0.1";
    const char* port = (argc > 2) ? argv[2] : "6000";

    try {
        net::Runtime runtime;
        net::Socket s = net::tcp_connect(host, port);
        std::cout << "Connected to " << host << ":" << port
            << ". Type a message, or /nick NAME, /who, /quit."
            << std::endl;

        std::thread rx(receiver, s.get());
        std::string line;

        while (std::getline(std::cin, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            if (line == "/quit") g_quitting = true;

            line += "\n";
            if (!net::send_all(s.get(), line.data(), line.size())) break;
            if (g_quitting) break;
        }

        if (!g_quitting) { // Ctrl+D / Ctrl+Z: leave politely
            g_quitting = true;
            const std::string q = "/quit\n";
            net::send_all(s.get(), q.data(), q.size());
        }

        rx.join(); // the server closes the connection after /quit
    }
    catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << "\n";
        return 1;
    }
}