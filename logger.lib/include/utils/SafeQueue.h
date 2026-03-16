#pragma once

#include <queue>
#include <mutex>
#include <condition_variable>

template <typename T>
class SafeQueue {
public:
    SafeQueue() = default;
    ~SafeQueue() = default;

    // Push item (copy)
    void push(const T& item) {
        {
            std::lock_guard<std::mutex> lock(_mutex);
            _queue.push(item);
        }
        _condition.notify_one();
    }

    // Push item (move)
    void push(T&& item) {
        {
            std::lock_guard<std::mutex> lock(_mutex);
            _queue.emplace(std::move(item));
        }
        _condition.notify_one();
    }

    // Try non-blocking pop
    bool tryPop(T& item) {
        std::lock_guard<std::mutex> lock(_mutex);
        if (_queue.empty()) return false;
        item = std::move(_queue.front());
        _queue.pop();
        return true;
    }

    // Blocking pop — event-driven style
    void waitAndPop(T& item) {
        std::unique_lock<std::mutex> lock(_mutex);
        _condition.wait(lock, [this] { return !_queue.empty(); });
        item = std::move(_queue.front());
        _queue.pop();
    }

    // Utility
    bool empty() const {
        std::lock_guard<std::mutex> lock(_mutex);
        return _queue.empty();
    }

    size_t size() const {
        std::lock_guard<std::mutex> lock(_mutex);
        return _queue.size();
    }

private:
    mutable std::mutex _mutex;
    std::queue<T> _queue;
    std::condition_variable _condition;
};
