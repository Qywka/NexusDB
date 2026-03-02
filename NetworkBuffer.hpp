#pragma once
#include <vector>
#include <cstdint>
#include <cstring>

class NetworkBuffer {
public:
    explicit NetworkBuffer(size_t cap = 4096) { m_data.reserve(cap); }

    NetworkBuffer(const NetworkBuffer&) = delete;
    NetworkBuffer& operator=(const NetworkBuffer&) = delete;
    
    NetworkBuffer(NetworkBuffer&& other) noexcept = default;
    NetworkBuffer& operator=(NetworkBuffer&& other) noexcept = default;

    uint8_t* writable_ptr() {
        if (m_data.size() < m_data.capacity()) m_data.resize(m_data.capacity());
        return m_data.data() + m_write_pos;
    }

    void commit(size_t len) { m_write_pos += len; m_data.resize(m_write_pos); }
    
    const uint8_t* data() const { return m_data.data() + m_read_pos; }
    size_t size() const { return m_write_pos - m_read_pos; }
    
    void consume(size_t len) {
        m_read_pos += len;
        if (m_read_pos == m_write_pos) m_read_pos = m_write_pos = 0;
    }

private:
    std::vector<uint8_t> m_data;
    size_t m_read_pos = 0;
    size_t m_write_pos = 0;
};