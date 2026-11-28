// chat_server.cpp
// Single-threaded multi-user chat server (Assignment 11, Section 11.3).
// One thread, one select() loop, up to 60 clients, line protocol on port 6000.

#include "net.hpp"

#include <csignal>
#include <cstdint>
#include <iostream>
#include <string>
#include <utility>
#include <vector>

namespace {

constexpr std::uint16_t SERVER_PORT = 6000;
constexpr std::size_t MAX_CLIENTS = 60;        // R1
constexpr std::size_t MAX_LINE_LENGTH = 1024;  // R9 (bytes, without the line ending)
constexpr std::size_t MAX_NAME_LENGTH = 16;    // R5
constexpr std::size_t RECV_CHUNK_SIZE = 4096;
constexpr int SELECT_TIMEOUT_MS = 1000;        // lets the loop notice Ctrl+C

// The listener plus 60 clients must fit in one fd_set (Windows limit is 64).
static_assert(MAX_CLIENTS + 1 <= FD_SETSIZE, "fd_set too small for MAX_CLIENTS");

// Everything the server remembers about one connected client.
struct Client {
    socket_t sock = INVALID_SOCKET_VALUE;
    std::string name;
    std::string address;
    std::string inbuf;                    // R9: bytes received but not yet a full line
    bool discarding_long_line = false;    // true while skipping the rest of an overlong line
    bool closing = false;                 // marked for removal (quit, error, disconnect)
};

std::vector<Client> g_clients;            // in join order
volatile std::sig_atomic_t g_stop_requested = 0;

void handle_interrupt(int) { g_stop_requested = 1; }

// ----------------------------- small helpers -------------------------------

std::string trim(const std::string& text) {
    const char* spaces = " \t";
    std::size_t first = text.find_first_not_of(spaces);
    if (first == std::string::npos) {
        return "";
    }
    std::size_t last = text.find_last_not_of(spaces);
    return text.substr(first, last - first + 1);
}

std::string to_lower_ascii(std::string text) {
    for (char& c : text) {
        if (c >= 'A' && c <= 'Z') {
            c = static_cast<char>(c - 'A' + 'a');
        }
    }
    return text;
}

// R5: 1-16 characters, ASCII letters, digits and underscore only.
bool is_valid_name(const std::string& name) {
    if (name.empty() || name.size() > MAX_NAME_LENGTH) {
        return false;
    }
    for (char c : name) {
        bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                  (c >= '0' && c <= '9') || c == '_';
        if (!ok) {
            return false;
        }
    }
    return true;
}

// Names are compared ignoring case, so "Anna" and "anna" count as the same.
bool name_in_use(const std::string& name) {
    std::string wanted = to_lower_ascii(name);
    for (const Client& c : g_clients) {
        if (to_lower_ascii(c.name) == wanted) {
            return true;
        }
    }
    return false;
}

// R3: user1, user2, ... first one that nobody is using.
std::string make_default_name() {
    for (int number = 1;; ++number) {
        std::string candidate = "user" + std::to_string(number);
        if (!name_in_use(candidate)) {
            return candidate;
        }
    }
}

Client* find_client(socket_t sock) {
    for (Client& c : g_clients) {
        if (c.sock == sock) {
            return &c;
        }
    }
    return nullptr;
}

// ----------------------------- sending -------------------------------------

// Every outgoing protocol line ends with '\n'. A failed send only marks the
// client for removal; the actual removal happens later in
// remove_closing_clients() so we never erase from g_clients while iterating.
void send_line(Client& client, const std::string& text) {
    if (client.closing) {
        return;
    }
    if (!send_all(client.sock, text + "\n")) {
        std::cout << "[server] send to " << client.name
                  << " failed: " << socket_error_text(get_socket_error()) << std::endl;
        client.closing = true;
    }
}

// Send to everybody except `except` (pass nullptr to include everybody).
void broadcast(const std::string& text, const Client* except) {
    for (Client& c : g_clients) {
        if (&c != except) {
            send_line(c, text);
        }
    }
}

// Close and forget every client marked closing, then tell the others.
// Looping handles the case where a "left" broadcast itself fails for someone.
void remove_closing_clients() {
    bool removed_one = true;
    while (removed_one) {
        removed_one = false;
        for (std::size_t i = 0; i < g_clients.size(); ++i) {
            if (!g_clients[i].closing) {
                continue;
            }
            Client gone = std::move(g_clients[i]);
            g_clients.erase(g_clients.begin() + static_cast<std::ptrdiff_t>(i));
            close_socket(gone.sock);
            std::cout << "[server] " << gone.name << " (" << gone.address
                      << ") disconnected. Clients: " << g_clients.size() << std::endl;
            broadcast(gone.name + " left", nullptr);  // R8
            removed_one = true;
            break;  // vector changed, restart the scan
        }
    }
}

// ----------------------------- protocol ------------------------------------

void handle_nick(Client& client, const std::string& requested) {
    if (!is_valid_name(requested)) {
        send_line(client, "Error: invalid name (use 1-16 letters, digits or underscore)");
        return;
    }
    if (name_in_use(requested)) {
        send_line(client, "Error: that name is in use");
        return;
    }
    std::string old_name = client.name;
    client.name = requested;
    std::cout << "[server] " << old_name << " is now " << client.name << std::endl;
    broadcast(old_name + " is now " + client.name, nullptr);  // everybody, including the sender
}

void handle_who(Client& client) {
    std::string reply = "Users:";
    for (const Client& c : g_clients) {
        reply += " " + c.name;
    }
    send_line(client, reply);
}

// Called once for every complete line (line ending already removed).
void handle_line(Client& client, const std::string& line) {
    if (trim(line).empty()) {
        return;  // ignore blank lines
    }

    if (line[0] == '/') {
        std::size_t space = line.find(' ');
        std::string command = to_lower_ascii(line.substr(0, space));
        std::string argument = (space == std::string::npos) ? "" : trim(line.substr(space + 1));

        if (command == "/nick") {
            handle_nick(client, argument);
        } else if (command == "/who") {
            handle_who(client);
        } else if (command == "/quit") {
            client.closing = true;  // R7: socket is closed and "X left" is sent later
        } else {
            send_line(client, "Error: unknown command");
        }
        return;
    }

    // R4: normal chat goes to everyone except the sender.
    std::cout << "[chat] " << client.name << ": " << line << std::endl;
    broadcast(client.name + ": " + line, &client);
}

// R9: turn the bytes in inbuf into complete lines.
void process_input(Client& client) {
    while (!client.closing) {
        std::size_t newline = client.inbuf.find('\n');

        if (newline == std::string::npos) {
            // No complete line yet. Keep the partial data, but never let it
            // grow without limit. (+1 leaves room for a trailing '\r'.)
            if (client.discarding_long_line) {
                client.inbuf.clear();
            } else if (client.inbuf.size() > MAX_LINE_LENGTH + 1) {
                send_line(client, "Error: line too long (max 1024 bytes), ignored");
                client.discarding_long_line = true;
                client.inbuf.clear();
            }
            return;
        }

        std::string line = client.inbuf.substr(0, newline);
        client.inbuf.erase(0, newline + 1);

        if (client.discarding_long_line) {
            client.discarding_long_line = false;  // this was the tail of the overlong line
            continue;
        }
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();                      // accept CRLF as well as LF
        }
        if (line.size() > MAX_LINE_LENGTH) {
            send_line(client, "Error: line too long (max 1024 bytes), ignored");
            continue;
        }
        handle_line(client, line);
    }
}

// ----------------------------- accepting -----------------------------------

void accept_new_client(socket_t listener) {
    std::string address;
    socket_t sock = accept_connection(listener, address);
    if (sock == INVALID_SOCKET_VALUE) {
        int error = get_socket_error();
        if (!is_transient_error(error)) {
            std::cout << "[server] accept() failed: " << socket_error_text(error) << std::endl;
        }
        return;
    }

    // R1: handle extra connections gracefully with a message, then close.
    if (g_clients.size() >= MAX_CLIENTS || !socket_fits_in_fd_set(sock)) {
        send_all(sock, "Error: server is full, try again later\n");
        close_socket(sock);
        std::cout << "[server] rejected " << address << " (server full)" << std::endl;
        return;
    }

    Client client;
    client.sock = sock;
    client.address = address;
    client.name = make_default_name();  // R3
    g_clients.push_back(std::move(client));
    Client& added = g_clients.back();

    std::cout << "[server] " << added.name << " connected from " << added.address
              << ". Clients: " << g_clients.size() << std::endl;

    send_line(added, "Welcome! Your name is " + added.name);
    broadcast(added.name + " joined", &added);  // R8
    remove_closing_clients();
}

// ----------------------------- reading -------------------------------------

void read_from_client(socket_t sock) {
    Client* client = find_client(sock);
    if (client == nullptr) {
        return;
    }

    char chunk[RECV_CHUNK_SIZE];
    int received = receive_some(sock, chunk, sizeof(chunk));

    if (received > 0) {
        client->inbuf.append(chunk, static_cast<std::size_t>(received));
        process_input(*client);
    } else if (received == 0) {
        client->closing = true;  // peer closed the connection
    } else {
        int error = get_socket_error();
        if (!is_transient_error(error)) {
            std::cout << "[server] recv from " << client->name
                      << " failed: " << socket_error_text(error) << std::endl;
            client->closing = true;
        }
    }
    remove_closing_clients();
}

}  // namespace

int main() {
    std::signal(SIGINT, handle_interrupt);

    if (!initialize_network()) {
        std::cerr << "Network initialization failed" << std::endl;
        return 1;
    }

    std::string error;
    socket_t listener = create_listening_socket(SERVER_PORT, error);
    if (listener == INVALID_SOCKET_VALUE) {
        std::cerr << "Error: " << error << std::endl;
        cleanup_network();
        return 1;
    }
    std::cout << "Server listening on port " << SERVER_PORT << std::endl;

    // MAIN LOOP (Section 11.3): select() over the listener and all clients.
    while (!g_stop_requested) {
        // 1. Build the fd_set.
        fd_set readable;
        FD_ZERO(&readable);
        FD_SET(listener, &readable);
        socket_t highest = listener;
        for (const Client& c : g_clients) {
            FD_SET(c.sock, &readable);
            if (c.sock > highest) {
                highest = c.sock;
            }
        }

        // 2. Wait for activity.
        int ready = wait_for_readable(&readable, highest, SELECT_TIMEOUT_MS);
        if (ready < 0) {
            std::cerr << "select() failed: " << socket_error_text(get_socket_error()) << std::endl;
            break;
        }
        if (ready == 0) {
            continue;  // timeout or interruption
        }

        // Remember which client sockets are ready before the client list changes.
        std::vector<socket_t> ready_clients;
        for (const Client& c : g_clients) {
            if (FD_ISSET(c.sock, &readable)) {
                ready_clients.push_back(c.sock);
            }
        }

        // 3. New connection.
        if (FD_ISSET(listener, &readable)) {
            accept_new_client(listener);
        }

        // 4./5. Data from clients, or disconnections.
        for (socket_t sock : ready_clients) {
            read_from_client(sock);
        }
    }

    std::cout << "Server shutting down" << std::endl;
    for (Client& c : g_clients) {
        close_socket(c.sock);
    }
    g_clients.clear();
    close_socket(listener);
    cleanup_network();
    return 0;
}
