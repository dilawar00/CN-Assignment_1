// daytime_client2.cpp - Section 5 (Tutorial 3): the daytime client again, now with net.hpp
// Same job as Tutorial 2. net::tcp_connect does getaddrinfo + socket + connect and
// tries each address until one works. The error is a readable text, not a number.
#include <iostream>
#include "net.hpp"

int main(int argc, char** argv) {
    const char* host = (argc > 1) ? argv[1] : "127.0.0.1";
    const char* port = (argc > 2) ? argv[2] : "1313";
    try {
        net::Runtime runtime;
        net::Socket s = net::tcp_connect(host, port);  // getaddrinfo + socket + connect
        char buf[256];
        for (;;) {                                     // read until the server closes
            long long n = net::recv_some(s.get(), buf, sizeof buf);
            if (n <= 0) break;                         // 0 = closed, < 0 = error
            std::cout.write(buf, static_cast<std::streamsize>(n));
        }
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << "\n";
        return 1;
    }
}
