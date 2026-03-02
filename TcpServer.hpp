#pragma once
#include "ThreadPool.hpp"
#include "DataStore.hpp"
#include "NetworkBuffer.hpp"
#include <sys/epoll.h>
#include <atomic>
#include <memory>
#include <string>
#include <chrono>

class TcpServer {
public:
    TcpServer(uint16_t port);
    void run();
    void stop();

private:
    struct Timestamps {
        std::string rel;
        std::string gmt;
        std::string msk; 
    };

    void handle_new_connection();
    void handle_client_data(int client_fd);
    void set_nonblocking(int fd);
    void update_epoll(int fd, uint32_t events);
    
    Timestamps get_current_timestamps();
    std::string escape_json(const std::string& s);
    void save_to_json(const std::string& filename);
    void load_from_json(const std::string& filename);

    int m_server_fd;
    int m_epoll_fd;
    std::atomic<bool> m_running{true};
    std::chrono::steady_clock::time_point m_start_time; 

    ThreadPool m_pool;
    DataStore<int, std::string> m_store;
    std::unordered_map<int, std::unique_ptr<NetworkBuffer>> m_buffers;
};