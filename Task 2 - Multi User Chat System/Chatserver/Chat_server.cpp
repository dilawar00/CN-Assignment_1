#include <cctype>
#include <iostream>
#include <map>
#include <string>
#include <vector>
#include "net.hpp"

constexpr size_t MAX_CLIENTS = 60; // R1
constexpr size_t MAX_LINE = 1024; // longest accepted line (without \n)
constexpr size_t MAX_NAME = 16; // R5

struct Client {
    net::Socket sock;
    std::string inbuf; // bytes received but not yet a full line (R9)
    std::string name;
    bool closing = false; // set by /quit, error or disconnect
};

static std::map<socket_t, Client> g_clients; // ordered by socket number
static std::vector<socket_t> g_to_remove; // clients to close after this round
static int g_next_id = 1;

// ---- helpers ---------------------------------------------------------------
static std::string lower(std::string s) {
    for (char& c : s)
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

static bool valid_name(const std::string& n) {
    if (n.empty() || n.size() > MAX_NAME) return false;
    for (char c : n) {
        unsigned char u = static_cast<unsigned char>(c);
        if (!(std::isalnum(u) || c == '_')) return false;
    }
    return true;
}

static bool name_in_use(const std::string& n, socket_t except) {
    const std::string ln = lower(n);
    for (auto& kv : g_clients)
        if (kv.first != except && lower(kv.second.name) == ln) return true;
    return false;
}

static std::string make_default_name() { // R3: user1, user2, ...
    for (;;) {
        std::string n = "user" + std::to_string(g_next_id++);
        if (!name_in_use(n, INVALID_SOCK)) return n;
    }
}

static void mark_closing(socket_t fd) {
    auto it = g_clients.find(fd);
    if (it != g_clients.end() && !it->second.closing) {
        it->second.closing = true;
        g_to_remove.push_back(fd);
    }
}

// Send one line to one client. If sending fails, the client is closed later.
static void send_to(socket_t fd, const std::string& text) {
    auto it = g_clients.find(fd);
    if (it == g_clients.end() || it->second.closing) return;
    const std::string line = text + "\n";
    if (!net::send_all(fd, line.data(), line.size())) mark_closing(fd);
}

static void broadcast(const std::string& text, socket_t except = INVALID_SOCK) {
    std::vector<socket_t> ids;
    for (auto& kv : g_clients) ids.push_back(kv.first);
    for (socket_t fd : ids)
        if (fd != except) send_to(fd, text);
}

// ---- one complete line from a client ---------------------------------------
static void handle_line(socket_t fd, const std::string& line) {
    Client& c = g_clients[fd];
    if (line.empty()) return;

    if (line[0] != '/') { // R4: chat text
        broadcast(c.name + ": " + line, fd);
        return;
    }

    std::string cmd = line, arg;
    size_t sp = line.find(' ');
    if (sp != std::string::npos) {
        cmd = line.substr(0, sp);
        arg = line.substr(sp + 1);
        size_t b = arg.find_first_not_of(' ');
        size_t e = arg.find_last_not_of(' ');
        arg = (b == std::string::npos) ? "" : arg.substr(b, e - b + 1);
    }

    cmd = lower(cmd);
    if (cmd == "/nick") { // R5
        if (!valid_name(arg)) {
            send_to(fd, "Error: name must be 1 to 16 letters, digits or _");
        }
        else if (name_in_use(arg, fd)) {
            send_to(fd, "Error: that name is in use");
        }
        else if (arg == c.name) {
            send_to(fd, "You are already " + arg);
        }
        else {
            std::string old = c.name;
            c.name = arg;
            std::cout << old << " is now " << arg << std::endl;
            broadcast(old + " is now " + arg);
        }
    }
    else if (cmd == "/who") { // R6
        std::string list = "Users:";
        for (auto& kv : g_clients) list += " " + kv.second.name;
        send_to(fd, list);
    }
    else if (cmd == "/quit") { // R7
        mark_closing(fd);
    }
    else {
        send_to(fd, "Error: unknown command " + cmd);
    }
}

// ---- data arrived from a client (R9: partial and merged lines) ---------------
static void handle_data(socket_t fd) {
    char buf[4096];
    long long n = net::recv_some(fd, buf, sizeof buf);
    if (n <= 0) {
        mark_closing(fd);
        return;
    }

    Client& c = g_clients[fd];
    if (c.closing) return;
    c.inbuf.append(buf, static_cast<size_t>(n));

    size_t pos;
    while (!c.closing && (pos = c.inbuf.find('\n')) != std::string::npos) {
        std::string line = c.inbuf.substr(0, pos);
        c.inbuf.erase(0, pos + 1);
        if (!line.empty() && line.back() == '\r') line.pop_back(); // telnet / ncat
        if (line.size() > MAX_LINE) {
            send_to(fd, "Error: line too long");
            mark_closing(fd);
            break;
        }
        handle_line(fd, line);
    }

    if (!c.closing && c.inbuf.size() > MAX_LINE) { // no newline and already too long
        send_to(fd, "Error: line too long");
        mark_closing(fd);
    }
}

// ---- close clients and tell the others (R8) ---------------------------------
static void remove_closed() {
    while (!g_to_remove.empty()) {
        std::vector<socket_t> list;
        list.swap(g_to_remove);
        for (socket_t fd : list) {
            auto it = g_clients.find(fd);
            if (it == g_clients.end()) continue;
            std::string name = it->second.name;
            g_clients.erase(it); // Socket destructor closes it
            std::cout << name << " left (" << g_clients.size() << " online)"
                << std::endl;
            broadcast(name + " left");
        }
    }
}

static void accept_client(net::Socket& listener) {
    sockaddr_storage peer{};
    sock_len peer_len = sizeof peer;
    net::Socket s(accept(listener.get(), reinterpret_cast<sockaddr*>(&peer),
        &peer_len));
    if (!s.valid()) return;

    if (g_clients.size() >= MAX_CLIENTS) { // R1
        const std::string msg = "Error: server full\n";
        net::send_all(s.get(), msg.data(), msg.size());
        return; // destructor closes the socket
    }

    const std::string where =
        net::peer_name(reinterpret_cast<sockaddr*>(&peer), peer_len);
    const socket_t fd = s.get();
    Client& c = g_clients[fd];
    c.sock = std::move(s);
    c.name = make_default_name();

    std::cout << c.name << " joined from " << where
        << " (" << g_clients.size() << " online)" << std::endl;
    send_to(fd, "Welcome! You are " + c.name +
        ". Commands: /nick NAME, /who, /quit");
    broadcast(c.name + " joined", fd); // R8
}

int main(int argc, char** argv) {
    const char* port = (argc > 1) ? argv[1] : "6000";
    try {
        net::Runtime runtime;
        net::Socket listener = net::tcp_listen(port);
        std::cout << "Chat server on port " << port << " (max " << MAX_CLIENTS
            << " clients). Press Ctrl+C to stop." << std::endl;

        for (;;) {
            fd_set rd;
            FD_ZERO(&rd);
            FD_SET(listener.get(), &rd);
            socket_t maxfd = listener.get();

            for (auto& kv : g_clients) {
                FD_SET(kv.first, &rd);
                if (kv.first > maxfd) maxfd = kv.first;
            }

            int r = select(static_cast<int>(maxfd) + 1, &rd, nullptr, nullptr, nullptr);
            if (r < 0) continue; // for example, interrupted

            if (FD_ISSET(listener.get(), &rd)) accept_client(listener);

            std::vector<socket_t> ready;
            for (auto& kv : g_clients)
                if (FD_ISSET(kv.first, &rd)) ready.push_back(kv.first);

            for (socket_t fd : ready)
                if (g_clients.count(fd)) handle_data(fd);

            remove_closed();
        }
    }
    catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << "\n";
        return 1;
    }
}