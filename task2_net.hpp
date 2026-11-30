// net.hpp
// Cross-platform TCP networking layer for Assignment 11 (Windows + Linux).
//
// ALL platform differences live in this file. chat_server.cpp and
// chat_client.cpp contain no platform-selection preprocessor directives.
//
// Windows : link with -lws2_32
// Linux   : compile the client with -pthread

#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>   // std::memset, std::strerror
#include <string>

// ---------------------------------------------------------------------------
// Platform headers
// ---------------------------------------------------------------------------
#if defined(_WIN32)
    #ifndef WIN32_LEAN_AND_MEAN
        #define WIN32_LEAN_AND_MEAN   // keep <windows.h> small
    #endif
    #ifndef NOMINMAX
        #define NOMINMAX              // stop windows.h from defining min/max macros
    #endif
    #ifndef _WIN32_WINNT
        #define _WIN32_WINNT 0x0601   // Windows 7 API level (getaddrinfo etc.)
    #endif
    #include <winsock2.h>
    #include <ws2tcpip.h>
#else
    #include <arpa/inet.h>
    #include <netdb.h>
    #include <netinet/in.h>
    #include <sys/select.h>
    #include <sys/socket.h>
    #include <sys/types.h>
    #include <unistd.h>
    #include <cerrno>
    #include <csignal>
    #ifndef MSG_NOSIGNAL
        #define MSG_NOSIGNAL 0        // some systems lack it; SIGPIPE is ignored instead
    #endif
#endif

// ---------------------------------------------------------------------------
// Common types
// ---------------------------------------------------------------------------
#if defined(_WIN32)
using socket_t = SOCKET;              // unsigned handle type on Windows
constexpr socket_t INVALID_SOCKET_VALUE = INVALID_SOCKET;
using socklen_type = int;
#else
using socket_t = int;                 // plain file descriptor on POSIX
constexpr socket_t INVALID_SOCKET_VALUE = -1;
using socklen_type = socklen_t;
#endif

// ---------------------------------------------------------------------------
// Start-up and shutdown of the networking subsystem
// ---------------------------------------------------------------------------

// Windows needs WSAStartup() before any socket call. On Linux nothing is
// required, but we ignore SIGPIPE so that writing to a closed socket returns
// an error instead of killing the process.
inline bool initialize_network() {
#if defined(_WIN32)
    WSADATA wsa_data;
    return WSAStartup(MAKEWORD(2, 2), &wsa_data) == 0;
#else
    std::signal(SIGPIPE, SIG_IGN);
    return true;
#endif
}

inline void cleanup_network() {
#if defined(_WIN32)
    WSACleanup();
#endif
}

// ---------------------------------------------------------------------------
// Errors
// ---------------------------------------------------------------------------

// Last socket error code (WSAGetLastError() on Windows, errno on Linux).
inline int get_socket_error() {
#if defined(_WIN32)
    return WSAGetLastError();
#else
    return errno;
#endif
}

// Human readable text for an error code returned by get_socket_error().
inline std::string socket_error_text(int code) {
#if defined(_WIN32)
    char* message = nullptr;
    DWORD length = FormatMessageA(
        FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM |
            FORMAT_MESSAGE_IGNORE_INSERTS,
        nullptr, static_cast<DWORD>(code), 0,
        reinterpret_cast<LPSTR>(&message), 0, nullptr);
    std::string text = (length != 0 && message != nullptr)
                           ? std::string(message, length)
                           : std::string("unknown error");
    if (message != nullptr) {
        LocalFree(message);
    }
    while (!text.empty() &&
           (text.back() == '\n' || text.back() == '\r' || text.back() == ' ')) {
        text.pop_back();
    }
    return text + " (code " + std::to_string(code) + ")";
#else
    return std::string(std::strerror(code)) + " (code " + std::to_string(code) + ")";
#endif
}

// True for errors that only mean "try again" (interrupted call).
inline bool is_transient_error(int code) {
#if defined(_WIN32)
    return code == WSAEINTR || code == WSAEWOULDBLOCK;
#else
    return code == EINTR || code == EAGAIN || code == EWOULDBLOCK;
#endif
}

// ---------------------------------------------------------------------------
// Closing
// ---------------------------------------------------------------------------
inline void close_socket(socket_t sock) {
    if (sock == INVALID_SOCKET_VALUE) {
        return;
    }
#if defined(_WIN32)
    closesocket(sock);
#else
    close(sock);
#endif
}

// Stop sending (the peer sees end-of-stream) but keep receiving.
inline void shutdown_send(socket_t sock) {
#if defined(_WIN32)
    shutdown(sock, SD_SEND);
#else
    shutdown(sock, SHUT_WR);
#endif
}

// Stop both directions. A recv() blocked in another thread returns at once.
inline void shutdown_both(socket_t sock) {
#if defined(_WIN32)
    shutdown(sock, SD_BOTH);
#else
    shutdown(sock, SHUT_RDWR);
#endif
}

// ---------------------------------------------------------------------------
// Sending and receiving
// ---------------------------------------------------------------------------

// Send every byte. send() may accept only part of the data, so loop until
// everything is written. Returns false on a real error. Blocking.
inline bool send_all(socket_t sock, const char* data, std::size_t length) {
    std::size_t total_sent = 0;
    while (total_sent < length) {
        std::size_t remaining = length - total_sent;
#if defined(_WIN32)
        int sent = send(sock, data + total_sent, static_cast<int>(remaining), 0);
        if (sent == SOCKET_ERROR) {
            if (is_transient_error(get_socket_error())) {
                continue;
            }
            return false;
        }
#else
        ssize_t sent = send(sock, data + total_sent, remaining, MSG_NOSIGNAL);
        if (sent < 0) {
            if (is_transient_error(get_socket_error())) {
                continue;
            }
            return false;
        }
#endif
        if (sent == 0) {
            return false;
        }
        total_sent += static_cast<std::size_t>(sent);
    }
    return true;
}

inline bool send_all(socket_t sock, const std::string& text) {
    return send_all(sock, text.data(), text.size());
}

// One recv() call. Returns bytes received, 0 when the peer closed the
// connection, or a negative value on error (see get_socket_error()).
inline int receive_some(socket_t sock, char* buffer, std::size_t capacity) {
#if defined(_WIN32)
    int received = recv(sock, buffer, static_cast<int>(capacity), 0);
    return received == SOCKET_ERROR ? -1 : received;
#else
    ssize_t received = recv(sock, buffer, capacity, 0);
    return received < 0 ? -1 : static_cast<int>(received);
#endif
}

// ---------------------------------------------------------------------------
// select() helpers
// ---------------------------------------------------------------------------

// A socket can only be placed in an fd_set if it fits. On Linux the descriptor
// number must be below FD_SETSIZE. On Windows fd_set stores a count of
// sockets, so any socket value is fine.
inline bool socket_fits_in_fd_set(socket_t sock) {
#if defined(_WIN32)
    (void)sock;
    return true;
#else
    return sock >= 0 && sock < FD_SETSIZE;
#endif
}

// Wait until a socket in *readable is ready or the timeout expires.
// `highest` is the largest socket in the set (Linux needs it, Windows ignores it).
// Returns >0 ready count, 0 on timeout or interruption, -1 on error.
inline int wait_for_readable(fd_set* readable, socket_t highest, int timeout_ms) {
    timeval timeout;
    timeout.tv_sec = timeout_ms / 1000;
    timeout.tv_usec = (timeout_ms % 1000) * 1000;
#if defined(_WIN32)
    (void)highest;
    int ready = select(0, readable, nullptr, nullptr, &timeout);
    if (ready == SOCKET_ERROR) {
        return is_transient_error(get_socket_error()) ? 0 : -1;
    }
#else
    int ready = select(highest + 1, readable, nullptr, nullptr, &timeout);
    if (ready < 0) {
        return is_transient_error(get_socket_error()) ? 0 : -1;
    }
#endif
    return ready;
}

// ---------------------------------------------------------------------------
// Socket creation helpers
// ---------------------------------------------------------------------------

// IPv4 TCP listening socket on all interfaces. On failure returns
// INVALID_SOCKET_VALUE and fills `error`.
inline socket_t create_listening_socket(std::uint16_t port, std::string& error) {
    socket_t listener = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (listener == INVALID_SOCKET_VALUE) {
        error = "socket() failed: " + socket_error_text(get_socket_error());
        return INVALID_SOCKET_VALUE;
    }

#if !defined(_WIN32)
    // Lets the server restart immediately on Linux. (On Windows this option
    // would allow port hijacking, so it is deliberately not used there.)
    int reuse = 1;
    setsockopt(listener, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse));
#endif

    sockaddr_in address;
    std::memset(&address, 0, sizeof(address));
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_ANY);  // all IPv4 interfaces
    address.sin_port = htons(port);

    if (bind(listener, reinterpret_cast<sockaddr*>(&address),
             static_cast<socklen_type>(sizeof(address))) != 0) {
        error = "bind() failed: " + socket_error_text(get_socket_error());
        close_socket(listener);
        return INVALID_SOCKET_VALUE;
    }
    if (listen(listener, SOMAXCONN) != 0) {
        error = "listen() failed: " + socket_error_text(get_socket_error());
        close_socket(listener);
        return INVALID_SOCKET_VALUE;
    }
    return listener;
}

// Accept one pending connection. `peer_ip` receives the dotted IPv4 address.
inline socket_t accept_connection(socket_t listener, std::string& peer_ip) {
    sockaddr_in peer;
    std::memset(&peer, 0, sizeof(peer));
    socklen_type peer_length = static_cast<socklen_type>(sizeof(peer));
    socket_t client = accept(listener, reinterpret_cast<sockaddr*>(&peer), &peer_length);
    if (client == INVALID_SOCKET_VALUE) {
        return INVALID_SOCKET_VALUE;
    }
    const char* text = inet_ntoa(peer.sin_addr);  // fine: server is single-threaded
    peer_ip = (text != nullptr) ? text : "unknown";
    return client;
}

// Connect to host:port over IPv4. `host` may be a dotted address or a name.
inline socket_t connect_to_server(const std::string& host, std::uint16_t port,
                                  std::string& error) {
    addrinfo hints;
    std::memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_protocol = IPPROTO_TCP;

    addrinfo* results = nullptr;
    int status = getaddrinfo(host.c_str(), std::to_string(port).c_str(), &hints, &results);
    if (status != 0) {
#if defined(_WIN32)
        error = "cannot resolve host '" + host + "': " + socket_error_text(get_socket_error());
#else
        error = "cannot resolve host '" + host + "': " + gai_strerror(status);
#endif
        return INVALID_SOCKET_VALUE;
    }

    socket_t connected = INVALID_SOCKET_VALUE;
    for (addrinfo* entry = results; entry != nullptr; entry = entry->ai_next) {
        socket_t sock = socket(entry->ai_family, entry->ai_socktype, entry->ai_protocol);
        if (sock == INVALID_SOCKET_VALUE) {
            error = "socket() failed: " + socket_error_text(get_socket_error());
            continue;
        }
        if (connect(sock, entry->ai_addr, static_cast<socklen_type>(entry->ai_addrlen)) == 0) {
            connected = sock;
            break;
        }
        error = "connect() failed: " + socket_error_text(get_socket_error());
        close_socket(sock);
    }
    freeaddrinfo(results);
    return connected;
}
