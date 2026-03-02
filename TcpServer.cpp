#include "TcpServer.hpp"
#include <iostream>
#include <netinet/in.h>
#include <unistd.h>
#include <fcntl.h>
#include <fstream>
#include <sstream>
#include <iomanip>
#include <ctime>
#include <cstring>

TcpServer::TcpServer(uint16_t port) : m_pool(std::thread::hardware_concurrency()) {
    m_start_time = std::chrono::steady_clock::now();

    m_server_fd = socket(AF_INET, SOCK_STREAM, 0);
    int opt = 1;
    setsockopt(m_server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port = htons(port);

    if (bind(m_server_fd, (struct sockaddr*)&addr, sizeof(addr)) < 0)
        throw std::runtime_error("Bind failed");

    listen(m_server_fd, SOMAXCONN);
    set_nonblocking(m_server_fd);

    load_from_json("users.json");

    m_epoll_fd = epoll_create1(0);
    update_epoll(m_server_fd, EPOLLIN);
}

TcpServer::Timestamps TcpServer::get_current_timestamps() {
    Timestamps ts;

    auto now_steady = std::chrono::steady_clock::now();
    auto seconds = std::chrono::duration_cast<std::chrono::seconds>(now_steady - m_start_time).count();
    char buf[32];
    snprintf(buf, sizeof(buf), "%02ld:%02ld:%02ld", seconds / 3600, (seconds % 3600) / 60, seconds % 60);
    ts.rel = buf;

    std::time_t now_c = std::time(nullptr);

    std::tm* gmt_tm = std::gmtime(&now_c);
    std::ostringstream oss_gmt;
    oss_gmt << std::put_time(gmt_tm, "%Y-%m-%d %H:%M:%S");
    ts.gmt = oss_gmt.str();

    std::time_t msk_c = now_c + (3 * 3600);
    std::tm* msk_tm = std::gmtime(&msk_c);
    std::ostringstream oss_msk;
    oss_msk << std::put_time(msk_tm, "%Y-%m-%d %H:%M:%S");
    ts.msk = oss_msk.str();

    return ts;
}

void TcpServer::handle_client_data(int client_fd) {
    char tmp[4096];
    ssize_t bytes = recv(client_fd, tmp, sizeof(tmp) - 1, 0);

    if (bytes > 0) {
        tmp[bytes] = '\0';
        Timestamps ts = get_current_timestamps();
        
        std::string json_entry = "{\"rel\":\"" + ts.rel + 
                                 "\",\"gmt\":\"" + ts.gmt + 
                                 "\",\"msk\":\"" + ts.msk + 
                                 "\",\"text\":\"" + escape_json(tmp) + "\"}";

        m_store.add(client_fd, std::move(json_entry));
        update_epoll(client_fd, EPOLLIN | EPOLLET | EPOLLONESHOT);
    } else {
        close(client_fd);
        m_buffers.erase(client_fd);
    }
}

std::string TcpServer::escape_json(const std::string& s) {
    std::ostringstream o;
    for (auto c : s) {
        switch (c) {
            case '"': o << "\\\""; break;
            case '\\': o << "\\\\"; break;
            case '\n': o << "\\n"; break;
            case '\r': o << "\\r"; break;
            case '\t': o << "\\t"; break;
            default: o << c;
        }
    }
    return o.str();
}

void TcpServer::save_to_json(const std::string& filename) {
    auto all_data = m_store.get_all();
    std::ofstream file(filename);
    if (!file.is_open()) return;

    file << "{\n";
    for (auto it = all_data.begin(); it != all_data.end(); ++it) {
        file << "  \"client_" << it->first << "\": [\n";
        const auto& history = it->second;
        for (size_t i = 0; i < history.size(); ++i) {
            file << "    " << history[i] << (i == history.size() - 1 ? "" : ",");
            file << "\n";
        }
        file << "  ]" << (std::next(it) == all_data.end() ? "" : ",") << "\n";
    }
    file << "}\n";
    std::cout << "[NexusDB] Data with timestamps saved to " << filename << std::endl;
}

void TcpServer::load_from_json(const std::string& filename) {
    std::ifstream file(filename);
    if (!file.is_open()) return;

    std::string line;
    int current_fd = -1;
    while (std::getline(file, line)) {
        if (line.find("\"client_") != std::string::npos) {
            size_t start = line.find("_") + 1;
            size_t end = line.find("\"", start);
            current_fd = std::stoi(line.substr(start, end - start));
        } else if (line.find("{") != std::string::npos && current_fd != -1) {
            m_store.add(current_fd, std::string(line));
        }
    }
}

void TcpServer::run() {
    epoll_event events[1024];
    while (m_running) {
        int nfds = epoll_wait(m_epoll_fd, events, 1024, 1000);
        for (int i = 0; i < nfds; ++i) {
            if (events[i].data.fd == m_server_fd) {
                handle_new_connection();
            } else {
                int fd = events[i].data.fd;
                m_pool.enqueue([this, fd] { handle_client_data(fd); });
            }
        }
    }
    save_to_json("users.json");
}

void TcpServer::handle_new_connection() {
    while (true) {
        int conn = accept(m_server_fd, nullptr, nullptr);
        if (conn < 0) break;
        set_nonblocking(conn);
        m_buffers[conn] = std::make_unique<NetworkBuffer>();
        update_epoll(conn, EPOLLIN | EPOLLET | EPOLLONESHOT);
    }
}

void TcpServer::stop() { m_running = false; }

void TcpServer::set_nonblocking(int fd) {
    fcntl(fd, F_SETFL, fcntl(fd, F_GETFL, 0) | O_NONBLOCK);
}

void TcpServer::update_epoll(int fd, uint32_t events) {
    epoll_event ev{};
    ev.events = events;
    ev.data.fd = fd;
    if (epoll_ctl(m_epoll_fd, EPOLL_CTL_MOD, fd, &ev) == -1) {
        epoll_ctl(m_epoll_fd, EPOLL_CTL_ADD, fd, &ev);
    }
}