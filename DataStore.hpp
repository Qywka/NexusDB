#pragma once
#include <unordered_map>
#include <vector>
#include <mutex>
#include <string>

template <typename K, typename V>
class DataStore {
public:
    void add(K key, V&& value) {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_data[key].push_back(std::move(value));
    }

    std::unordered_map<K, std::vector<V>> get_all() {
        std::lock_guard<std::mutex> lock(m_mutex);
        return m_data;
    }

    void remove(K key) {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_data.erase(key);
    }

private:
    std::unordered_map<K, std::vector<V>> m_data;
    std::mutex m_mutex;
};