#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#pragma comment(lib, "Ws2_32.lib")
typedef SOCKET sock_t;
typedef int sock_len_t;
#define BAD_SOCKET INVALID_SOCKET
#define CLOSE_SOCKET closesocket
#define LAST_ERROR() WSAGetLastError()
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#include <cerrno>
typedef int sock_t;
typedef socklen_t sock_len_t;
#define BAD_SOCKET (-1)
#define CLOSE_SOCKET close
#define LAST_ERROR() errno
#endif
// Generate current date and time
static void make_time_text(char* text, size_t size)
{
    std::time_t now = std::time(nullptr);
    std::tm local{};
#ifdef _WIN32
    if (localtime_s(&local, &now) != 0)
    {
        std::snprintf(text, size, "Time unavailable\r\n");
        return;
    }
#else
    std::tm* time_info = std::localtime(&now);
    if (time_info == nullptr)
    {
        std::snprintf(text, size, "Time unavailable\r\n");
        return;
    }
#endif
    std::strftime(
        text,
        size,
        "%a %b %d %H:%M:%S %Y\r\n",
        &local
    );
}
int main(int argc, char** argv)
{
    unsigned short port = 1313;
    // Read port number from command line
    if (argc > 1)
    {
        char* end;
        long value = std::strtol(argv[1], &end, 10);
        if (*end != '\0' || value < 1 || value > 65535)
        {
            std::fprintf(stderr, "Invalid port number.\n");
            return 1;
        }
        port = static_cast<unsigned short>(value);
    }
#ifdef _WIN32
    // Initialize Winsock
    WSADATA wsa;
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0)
    {
        std::fprintf(stderr, "WSAStartup failed.\n");
        return 1;
    }
#endif
    // Create TCP socket
    sock_t listener = socket(AF_INET, SOCK_STREAM, 0);
    if (listener == BAD_SOCKET)
    {
        std::fprintf(stderr,
            "Socket creation failed: %d\n",
            LAST_ERROR());
#ifdef _WIN32
        WSACleanup();
#endif
        return 1;
    }
#ifndef _WIN32
    int on = 1;
    setsockopt(listener, SOL_SOCKET, SO_REUSEADDR, &on, sizeof(on));
#endif
    // Configure server address
    sockaddr_in addr;
    std::memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons(port);
    // Bind socket
    if (bind(listener,
        reinterpret_cast<sockaddr*>(&addr),
        sizeof(addr)) != 0)
    {
        std::fprintf(stderr,
            "Bind failed: %d. Port may be in use.\n",
            LAST_ERROR());
        CLOSE_SOCKET(listener);
#ifdef _WIN32
        WSACleanup();
#endif
        return 1;
    }
    // Listen for connections
    if (listen(listener, 5) != 0)
    {
        std::fprintf(stderr,
            "Listen failed: %d\n",
            LAST_ERROR());

        CLOSE_SOCKET(listener);

#ifdef _WIN32
        WSACleanup();
#endif
        return 1;
    }

    std::printf("Daytime server running on port %u.\n", port);
    std::printf("Press Ctrl+C to stop the server.\n");
    std::fflush(stdout);

    // Accept client connections
    while (true)
    {
        sockaddr_in peer;
        sock_len_t peer_len = sizeof(peer);

        sock_t client = accept(
            listener,
            reinterpret_cast<sockaddr*>(&peer),
            &peer_len
        );

        if (client == BAD_SOCKET)
        {
            std::fprintf(stderr,
                "Accept failed: %d\n",
                LAST_ERROR());
            continue;
        }

        // Convert client IP address to text
        char ip[INET_ADDRSTRLEN] = "Unknown";


#ifdef _WIN32
        InetNtopA(
            AF_INET,
            &peer.sin_addr,
            ip,
            sizeof(ip)
        );
#else

        inet_ntop(
            AF_INET,
            &peer.sin_addr,
            ip,
            sizeof(ip)
        );
#endif

        std::printf(
            "Client %s:%u connected.\n",
            ip,
            static_cast<unsigned>(ntohs(peer.sin_port))
        );

        std::fflush(stdout);

        // Generate current date and time
        char text[64];
        make_time_text(text, sizeof(text));

        // Send complete message
        size_t total_sent = 0;
        size_t message_length = std::strlen(text);

        while (total_sent < message_length)
        {
            int sent = send(
                client,
                text + total_sent,
                static_cast<int>(message_length - total_sent),
                0
            );

            if (sent <= 0)
            {
                std::fprintf(stderr,
                    "Send failed: %d\n",
                    LAST_ERROR());
                break;
            }

            total_sent += static_cast<size_t>(sent);
        }

        // Close client connection
        CLOSE_SOCKET(client);

        std::printf("Client disconnected.\n");
        std::fflush(stdout);
    }

    CLOSE_SOCKET(listener);

#ifdef _WIN32
    WSACleanup();
#endif

    return 0;
}


