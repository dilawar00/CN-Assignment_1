// web_server.cpp - Tutorial 5: static web server (GCC 6.3.0 Windows compatible)
#include <windows.h>
#include <cctype>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include "net.hpp"

constexpr size_t MAX_HEAD = 8192;

static bool wait_readable(socket_t s, int ms) {
    fd_set set;
    FD_ZERO(&set);
    FD_SET(s, &set);
    timeval tv{};
    tv.tv_sec = ms / 1000;
    tv.tv_usec = (ms % 1000) * 1000;
    return select(0, &set, nullptr, nullptr, &tv) > 0;
}

static bool recv_http_head(socket_t s, std::string& head) {
    head.clear();
    char ch;
    while (head.size() < MAX_HEAD) {
        if (!wait_readable(s, 5000)) return false;
        long long r = net::recv_some(s, &ch, 1);
        if (r <= 0) return false;
        head.push_back(ch);
        if (head.size() >= 4 && head.substr(head.size() - 4) == "\r\n\r\n")
            return true;
    }
    return false;
}

static std::string mime_type(const std::string& p) {
    size_t dot = p.find_last_of('.');
    std::string ext = (dot == std::string::npos) ? "" : p.substr(dot);
    for (char& c : ext) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    if (ext == ".html" || ext == ".htm") return "text/html; charset=utf-8";
    if (ext == ".css")  return "text/css; charset=utf-8";
    if (ext == ".js")   return "text/javascript; charset=utf-8";
    if (ext == ".txt")  return "text/plain; charset=utf-8";
    if (ext == ".png")  return "image/png";
    if (ext == ".jpg" || ext == ".jpeg") return "image/jpeg";
    if (ext == ".svg")  return "image/svg+xml";
    return "application/octet-stream";
}

static void send_response(socket_t s, int code, const std::string& reason,
                          const std::string& type, const std::string& body,
                          bool send_body = true) {
    std::ostringstream oss;
    oss << "HTTP/1.0 " << code << " " << reason << "\r\n"
        << "Content-Type: " << type << "\r\n"
        << "Content-Length: " << body.size() << "\r\n"
        << "Connection: close\r\n"
        << "\r\n";
    std::string head = oss.str();
    if (!net::send_all(s, head.data(), head.size())) return;
    if (send_body && !body.empty())
        net::send_all(s, body.data(), body.size());
}

static bool is_dir(const std::string& path) {
    DWORD attr = GetFileAttributesA(path.c_str());
    return (attr != INVALID_FILE_ATTRIBUTES) && (attr & FILE_ATTRIBUTE_DIRECTORY);
}

static bool safe_resolve(const std::string& root, std::string url_path, std::string& resolved) {
    size_t q = url_path.find_first_of("?#");
    if (q != std::string::npos) url_path.resize(q);
    if (url_path.empty() || url_path[0] != '/') return false;
    if (url_path.find('\0') != std::string::npos) return false;

    std::string rel;
    std::stringstream ss(url_path.substr(1));
    std::string part;
    while (std::getline(ss, part, '/')) {
        if (part.empty() || part == ".") continue;
        if (part == "..") return false;
        if (!rel.empty()) rel += "\\";
        rel += part;
    }

    std::string candidate = rel.empty() ? root : (root + "\\" + rel);
    if (is_dir(candidate)) candidate += "\\index.html";
    resolved = candidate;
    return true;
}

static void handle_client(socket_t s, const std::string& root, const std::string& who) {
    std::string head;
    if (!recv_http_head(s, head)) return;

    size_t line_end = head.find("\r\n");
    std::string line = head.substr(0, line_end);
    std::istringstream iss(line);
    std::string method, target, version;
    iss >> method >> target >> version;

    int status = 0;
    if (method.empty() || target.empty() || version.rfind("HTTP/", 0) != 0) {
        status = 400;
        send_response(s, 400, "Bad Request", "text/plain; charset=utf-8", "400 Bad Request\n");
    } else if (method != "GET" && method != "HEAD") {
        status = 405;
        send_response(s, 405, "Method Not Allowed", "text/plain; charset=utf-8",
                      "405 Method Not Allowed\n");
    } else {
        std::string file;
        if (!safe_resolve(root, target, file)) {
            status = 403;
            send_response(s, 403, "Forbidden", "text/plain; charset=utf-8", "403 Forbidden\n");
        } else {
            std::ifstream in(file.c_str(), std::ios::binary);
            if (!in) {
                status = 404;
                send_response(s, 404, "Not Found", "text/plain; charset=utf-8", "404 Not Found\n");
            } else {
                std::ostringstream buf;
                buf << in.rdbuf();
                std::string body = buf.str();
                status = 200;
                send_response(s, 200, "OK", mime_type(file), body, method == "GET");
            }
        }
    }
    std::cout << who << " " << method << " " << target << " -> " << status << "\n";
}

int main(int argc, char** argv) {
    const char* port = (argc > 1) ? argv[1] : "8080";
    std::string root = (argc > 2) ? argv[2] : "www";
    try {
        if (!is_dir(root)) {
            std::cerr << "Root directory not found: " << root << "\n";
            return 2;
        }
        net::Runtime runtime;
        net::Socket listener = net::tcp_listen(port);
        std::cout << "Web server: http://localhost:" << port
                  << "/ (files from the folder \"" << root << "\")\n";
        for (;;) {
            sockaddr_storage peer{};
            sock_len plen = sizeof peer;
            net::Socket client(accept(listener.get(),
                               reinterpret_cast<sockaddr*>(&peer), &plen));
            if (!client.valid()) continue;
            std::string who = net::peer_name(reinterpret_cast<sockaddr*>(&peer), plen);
            handle_client(client.get(), root, who);
        }
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << "\n";
        return 1;
    }
}