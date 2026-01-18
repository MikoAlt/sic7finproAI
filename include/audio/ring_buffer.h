#ifndef RING_BUFFER_H
#define RING_BUFFER_H

#include <Arduino.h>
#include <atomic>
#include <new>

template<size_t CAPACITY>
class RingBuffer {
public:
    RingBuffer() : head_(0), tail_(0) {
        buffer_ = new (std::nothrow) uint8_t[CAPACITY];
        if (!buffer_) {
            Serial.println("[ERROR] RingBuffer allocation failed!");
        }
    }

    ~RingBuffer() {
        if (buffer_) {
            delete[] buffer_;
        }
    }

    bool write(const uint8_t* data, size_t len) {
        if (!buffer_) return false;
        size_t currentHead = head_.load(std::memory_order_relaxed);
        size_t currentTail = tail_.load(std::memory_order_acquire);

        size_t freeSpace = (currentTail - currentHead - 1 + CAPACITY) % CAPACITY;
        if (len > freeSpace) {
            return false;
        }

        for (size_t i = 0; i < len; i++) {
            buffer_[(currentHead + i) % CAPACITY] = data[i];
        }

        head_.store((currentHead + len) % CAPACITY, std::memory_order_release);
        return true;
    }

    size_t read(uint8_t* data, size_t maxLen) {
        if (!buffer_) return 0;
        size_t currentHead = head_.load(std::memory_order_acquire);
        size_t currentTail = tail_.load(std::memory_order_relaxed);

        size_t available = (currentHead - currentTail + CAPACITY) % CAPACITY;
        size_t toRead = (maxLen < available) ? maxLen : available;

        for (size_t i = 0; i < toRead; i++) {
            data[i] = buffer_[(currentTail + i) % CAPACITY];
        }

        tail_.store((currentTail + toRead) % CAPACITY, std::memory_order_release);
        return toRead;
    }

    size_t available() const {
        size_t currentHead = head_.load(std::memory_order_acquire);
        size_t currentTail = tail_.load(std::memory_order_relaxed);
        return (currentHead - currentTail + CAPACITY) % CAPACITY;
    }

    size_t freeSpace() const {
        return CAPACITY - available() - 1;
    }

    void reset() {
        head_.store(0, std::memory_order_release);
        tail_.store(0, std::memory_order_release);
    }

private:
    uint8_t* buffer_;
    std::atomic<size_t> head_;
    std::atomic<size_t> tail_;
};

#endif
