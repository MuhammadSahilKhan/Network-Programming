#include <iostream>
#include <thread>
#include <mutex>
#include <atomic>
#include "net.hpp"

std::mutex cout_mutex;
std::atomic<int> active_clients(0);

void handle_client(net::Socket client) {

    active_clients++;

    {
        std::lock_guard<std::mutex> lock(cout_mutex);
        std::cout << "Client connected. Active clients: "
                  << active_clients << "\n";
    }

    char buffer[1024];
    int bytes;

    while ((bytes = recv(client.get(), buffer, sizeof(buffer), 0)) > 0) {

        if (!net::send_all(client.get(), buffer, bytes)) {
            break;
        }
    }

    active_clients--;

    {
        std::lock_guard<std::mutex> lock(cout_mutex);
        std::cout << "Client disconnected. Active clients: "
                  << active_clients << "\n";
    }
}

int main(int argc, char** argv) {

    const char* port = (argc > 1) ? argv[1] : "5000";

    try {
        net::Runtime runtime;
        net::Socket listener = net::tcp_listen(port);

        std::cout << "Thread server running on port "
                  << port << "\n";

        for (;;) {

            net::Socket client(accept(listener.get(), nullptr, nullptr));

            if (!client.valid()) continue;

            std::thread(handle_client, std::move(client)).detach();
        }
    }
    catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << "\n";
        return 1;
    }
}