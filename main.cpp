#include "TcpServer.hpp"
#include <csignal>
#include <iostream>

TcpServer* g_server = nullptr;

void handle_sig(int) {
    if (g_server) g_server->stop();
}

int main() {
    std::signal(SIGINT, handle_sig);
    
    try {
        TcpServer server(12345);
        g_server = &server;
        server.run();
    } catch (const std::exception& e) {
        std::cerr << "Fatal error: " << e.what() << std::endl;
    }

    std::cout << "Server gracefully stopped." << std::endl;
    return 0;
}