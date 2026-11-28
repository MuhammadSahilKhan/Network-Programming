// chat_client.cpp
// Chat client with exactly two threads (Assignment 11, Section 11.3):
//   main thread     : reads the keyboard and sends lines to the server
//   receiver thread : receives from the server and prints immediately
//
// Usage: chat_client [host] [port]     (defaults: 127.0.0.1 6000)

#include "net.hpp"

#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <mutex>
#include <string>
#include <thread>

namespace {

constexpr std::uint16_t DEFAULT_PORT = 6000;
constexpr const char* DEFAULT_HOST = "127.0.0.1";
constexpr std::size_t MAX_LINE_LENGTH = 1024;
constexpr std::size_t RECV_CHUNK_SIZE = 2048;

// Shared state between the two threads. All of it is atomic or mutex-guarded.
std::atomic<bool> g_server_closed{false};    // receiver -> main: server went away
std::atomic<bool> g_quit_requested{false};   // main -> receiver: we are leaving on purpose
std::atomic<bool> g_receiver_done{false};    // receiver -> main: thread is about to end
std::mutex g_console_mutex;                  // keeps console output from two threads tidy

bool parse_port(const char* text, std::uint16_t& port) {
    char* end = nullptr;
    long value = std::strtol(text, &end, 10);
    if (end == text || *end != '\0' || value < 1 || value > 65535) {
        return false;
    }
    port = static_cast<std::uint16_t>(value);
    return true;
}

// Receiving thread: print whatever the server sends, as soon as it arrives.
// The server ends every message with '\n', so printing the raw bytes gives
// correct lines even when TCP delivers them in pieces.
void receiver_thread(socket_t sock) {
    char buffer[RECV_CHUNK_SIZE];
    while (true) {
        int received = receive_some(sock, buffer, sizeof(buffer));
        if (received > 0) {
            std::lock_guard<std::mutex> lock(g_console_mutex);
            std::cout.write(buffer, received);
            std::cout.flush();
            continue;
        }
        if (received < 0 && is_transient_error(get_socket_error())) {
            continue;
        }
        break;  // 0 = server closed the connection, <0 = error or our own shutdown
    }

    if (!g_quit_requested) {
        g_server_closed = true;
        std::lock_guard<std::mutex> lock(g_console_mutex);
        std::cout << "[Disconnected from server. Press Enter to exit.]" << std::endl;
    }
    g_receiver_done = true;
}

}  // namespace

int main(int argc, char* argv[]) {
    std::string host = DEFAULT_HOST;
    std::uint16_t port = DEFAULT_PORT;

    if (argc > 3) {
        std::cerr << "Usage: " << argv[0] << " [host] [port]" << std::endl;
        return 1;
    }
    if (argc >= 2) {
        host = argv[1];
    }
    if (argc == 3 && !parse_port(argv[2], port)) {
        std::cerr << "Error: invalid port '" << argv[2] << "'" << std::endl;
        return 1;
    }

    if (!initialize_network()) {
        std::cerr << "Network initialization failed" << std::endl;
        return 1;
    }

    // 1. Connect.
    std::string error;
    socket_t sock = connect_to_server(host, port, error);
    if (sock == INVALID_SOCKET_VALUE) {
        std::cerr << "Error: " << error << std::endl;
        cleanup_network();
        return 1;
    }
    std::cout << "Connected to " << host << ":" << port << ". Type /quit to leave." << std::endl;

    // 2. Start the one and only extra thread.
    std::thread receiver(receiver_thread, sock);

    // 3. Main thread: keyboard -> server.
    std::string line;
    while (!g_server_closed) {
        if (!std::getline(std::cin, line)) {
            break;  // end of input (Ctrl+D / Ctrl+Z): behave like /quit
        }
        if (g_server_closed) {
            break;  // the server left while we were typing
        }
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        if (line == "/quit") {
            break;
        }
        if (line.empty()) {
            continue;
        }
        if (line.size() > MAX_LINE_LENGTH) {
            std::lock_guard<std::mutex> lock(g_console_mutex);
            std::cout << "Error: line too long (max 1024 bytes), not sent" << std::endl;
            continue;
        }
        if (!send_all(sock, line + "\n")) {  // add the line delimiter
            if (!g_server_closed) {
                std::lock_guard<std::mutex> lock(g_console_mutex);
                std::cout << "Error: send failed: " << socket_error_text(get_socket_error())
                          << std::endl;
            }
            g_server_closed = true;
            break;
        }
    }

    // 4. Coordinated shutdown.
    if (!g_server_closed) {
        // We are leaving on purpose: tell the server, then let it close the
        // connection so the receiver thread ends by itself.
        g_quit_requested = true;
        send_all(sock, "/quit\n");
        shutdown_send(sock);
        for (int waited_ms = 0; waited_ms < 2000 && !g_receiver_done; waited_ms += 50) {
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
    }
    g_quit_requested = true;
    shutdown_both(sock);   // wakes up a recv() that is still blocked
    receiver.join();       // never exit with a running thread
    close_socket(sock);    // only the main thread closes the socket, after the join
    cleanup_network();

    std::cout << "Disconnected." << std::endl;
    return 0;
}
