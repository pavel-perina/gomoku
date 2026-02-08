#pragma once

#include <string>
#include <queue>
#include <memory>
#include <mutex>
#include <condition_variable>

namespace Gomoku {

class Connection {
public:
    virtual ~Connection() = default;
    virtual void send(const std::string& msg) = 0;
    virtual std::string recv() = 0;
    virtual bool isOpen() const = 0;
    virtual void close() = 0;
};

// Bidirectional local connection pair
// Call createLocalPair() to get two connected endpoints
class LocalConnection : public Connection {
public:
    ~LocalConnection() override {
        close();
        // Null out peer's back-pointer so it doesn't dangle
        if (m_peer) {
            m_peer->m_peer = nullptr;
        }
    }

    void send(const std::string& msg) override {
        if (!m_open || !m_peer) return;
        std::lock_guard<std::mutex> lock(m_peer->m_mutex);
        m_peer->m_inbox.push(msg);
        m_peer->m_cv.notify_one();
    }
    
    std::string recv() override {
        std::unique_lock<std::mutex> lock(m_mutex);
        m_cv.wait(lock, [this] { return !m_inbox.empty() || !m_open; });
        
        if (!m_open && m_inbox.empty()) {
            return "";
        }
        
        std::string msg = m_inbox.front();
        m_inbox.pop();
        return msg;
    }
    
    bool isOpen() const override { return m_open; }
    
    void close() override {
        if (!m_open) return;
        m_open = false;
        if (m_peer) {
            m_peer->m_open = false;
            m_peer->m_cv.notify_one();
        }
        m_cv.notify_one();
    }
    
    static std::pair<std::unique_ptr<LocalConnection>, std::unique_ptr<LocalConnection>> createPair() {
        auto a = std::unique_ptr<LocalConnection>(new LocalConnection());
        auto b = std::unique_ptr<LocalConnection>(new LocalConnection());
        a->m_peer = b.get();
        b->m_peer = a.get();
        return {std::move(a), std::move(b)};
    }

private:
    LocalConnection() = default;
    
    LocalConnection* m_peer = nullptr;
    std::queue<std::string> m_inbox;
    std::mutex m_mutex;
    std::condition_variable m_cv;
    bool m_open = true;
};

} // namespace Gomoku
