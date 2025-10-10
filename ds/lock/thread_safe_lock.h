#ifndef THREAD_SAFE_LOCK_H
#define THREAD_SAFE_LOCK_H
#include <vector>
#include <shared_mutex>
#include <functional>
#include <cstddef>
#include <mutex>
#include <thread>
#include <atomic>
#include <chrono>
#include <memory>
#include <unordered_set>
template <size_t NumStripes = 64, typename UnderlyingMutex = std::shared_mutex>
class StripedSharedMutex {
public:
    StripedSharedMutex() : stripes_(NumStripes) {}

    // 避免全局锁，这些方法实际上很少使用
    void lock() = delete;
    void unlock() = delete;
    void lock_shared() = delete;
    void unlock_shared() = delete;
    bool try_lock() = delete;
    bool try_lock_shared() = delete;

    // 核心功能：获取分段锁
    UnderlyingMutex& stripe(size_t i) noexcept {
        return stripes_[i % NumStripes];
    }
    const UnderlyingMutex& stripe(size_t i) const noexcept {
        return stripes_[i % NumStripes];
    }

    constexpr size_t stripes() const noexcept { return NumStripes; }

    // 优化：更好的哈希分布
    template<typename Key>
    size_t stripe_index(const Key& key) const noexcept {
        auto hash = std::hash<Key>{}(key);
        hash ^= hash >> 33;  // 更好的哈希混合
        hash *= 0xff51afd7ed558ccdULL;
        hash ^= hash >> 33;
        hash *= 0xc4ceb9fe1a85ec53ULL;
        hash ^= hash >> 33;
        return hash % NumStripes;
    }

    // 批量锁管理器
    template<typename Container>
    class StripeGuard {
    public:
        StripeGuard(StripedSharedMutex& parent, const Container& keys) : parent_(parent) {
            locks_.reserve(keys.size());
            for (const auto& key : keys) {
                size_t idx = parent_.stripe_index(key);
                if (locked_stripes_.find(idx) == locked_stripes_.end()) {
                    parent_.stripe(idx).lock_shared();
                    locked_stripes_.insert(idx);
                }
            }
        }

        ~StripeGuard() {
            for (size_t idx : locked_stripes_) {
                parent_.stripe(idx).unlock_shared();
            }
        }

    private:
        StripedSharedMutex& parent_;
        std::vector<size_t> locks_;
        std::unordered_set<size_t> locked_stripes_;
    };

private:
    alignas(64) std::vector<UnderlyingMutex> stripes_;  // 缓存行对齐
};


class SpinSharedMutex {
    static constexpr uint32_t WRITER_MASK = 0x80000000;
    static constexpr uint32_t READER_MASK = 0x7FFFFFFF;
    static constexpr uint32_t MAX_READERS = READER_MASK;
    static constexpr uint32_t SPIN_THRESHOLD = 1000;

    alignas(64) std::atomic<uint32_t> state_{0};  // 缓存行对齐

public:
    void lock() noexcept {
        // 首先尝试快速获取
        uint32_t expected = 0;
        if (state_.compare_exchange_strong(expected, WRITER_MASK,
                                          std::memory_order_acquire)) {
            return;
        }

        // 自旋等待，采用指数退避
        int spin_count = 0;
        int backoff = 1;

        while (true) {
            expected = 0;
            if (state_.compare_exchange_weak(expected, WRITER_MASK,
                                           std::memory_order_acquire)) {
                return;
            }

            // 指数退避
            if (spin_count < SPIN_THRESHOLD) {
                for (int i = 0; i < backoff; ++i) {
                    std::this_thread::yield();
                }
                spin_count++;
                backoff = std::min(backoff * 2, 256);
            } else {
                // 长时间等待，sleep更长时间
                std::this_thread::sleep_for(std::chrono::microseconds(10));
            }
        }
    }

    void unlock() noexcept {
        state_.store(0, std::memory_order_release);
    }

    bool try_lock() noexcept {
        uint32_t expected = 0;
        return state_.compare_exchange_strong(expected, WRITER_MASK,
                                            std::memory_order_acquire);
    }

    void lock_shared() noexcept {
        uint32_t current = state_.load(std::memory_order_relaxed);
        int spin_count = 0;
        int backoff = 1;

        while (true) {
            // 检查是否有写锁
            if (current & WRITER_MASK) {
                if (spin_count < SPIN_THRESHOLD) {
                    for (int i = 0; i < backoff; ++i) {
                        std::this_thread::yield();
                    }
                    spin_count++;
                    backoff = std::min(backoff * 2, 256);
                } else {
                    std::this_thread::sleep_for(std::chrono::microseconds(1));
                }
                current = state_.load(std::memory_order_relaxed);
                continue;
            }

            // 检查读锁是否溢出
            if (current >= MAX_READERS) {
                std::this_thread::yield();
                current = state_.load(std::memory_order_relaxed);
                continue;
            }

            // 尝试获取读锁
            if (state_.compare_exchange_weak(current, current + 1,
                                           std::memory_order_acquire)) {
                return;
            }

            // CAS失败，重新加载状态
            current = state_.load(std::memory_order_relaxed);
        }
    }

    void unlock_shared() noexcept {
        state_.fetch_sub(1, std::memory_order_release);
    }

    bool try_lock_shared() noexcept {
        uint32_t current = state_.load(std::memory_order_acquire);

        // 检查写锁和溢出
        if ((current & WRITER_MASK) || (current >= MAX_READERS)) {
            return false;
        }

        return state_.compare_exchange_strong(current, current + 1,
                                            std::memory_order_acquire);
    }

    // RAII锁管理器
    class UniqueGuard {
    public:
        explicit UniqueGuard(SpinSharedMutex& mutex) : mutex_(mutex) {
            mutex_.lock();
        }
        ~UniqueGuard() {
            mutex_.unlock();
        }
        UniqueGuard(const UniqueGuard&) = delete;
        UniqueGuard& operator=(const UniqueGuard&) = delete;
    private:
        SpinSharedMutex& mutex_;
    };

    class SharedGuard {
    public:
        explicit SharedGuard(SpinSharedMutex& mutex) : mutex_(mutex) {
            mutex_.lock_shared();
        }
        ~SharedGuard() {
            mutex_.unlock_shared();
        }
        SharedGuard(const SharedGuard&) = delete;
        SharedGuard& operator=(const SharedGuard&) = delete;
    private:
        SpinSharedMutex& mutex_;
    };
};

struct NullMutex {
    void lock() noexcept {}
    void unlock() noexcept {}
    bool try_lock() noexcept { return true; }

    // RAII锁管理器
    class Guard {
    public:
        explicit Guard(NullMutex&) noexcept {}
        ~Guard() noexcept = default;
        Guard(const Guard&) = delete;
        Guard& operator=(const Guard&) = delete;
    };
};

struct NullSharedMutex : NullMutex {
    void lock_shared() noexcept {}
    void unlock_shared() noexcept {}
    bool try_lock_shared() noexcept { return true; }

    // RAII锁管理器
    class UniqueGuard {
    public:
        explicit UniqueGuard(NullSharedMutex&) noexcept {}
        ~UniqueGuard() noexcept = default;
        UniqueGuard(const UniqueGuard&) = delete;
        UniqueGuard& operator=(const UniqueGuard&) = delete;
    };

    class SharedGuard {
    public:
        explicit SharedGuard(NullSharedMutex&) noexcept {}
        ~SharedGuard() noexcept = default;
        SharedGuard(const SharedGuard&) = delete;
        SharedGuard& operator=(const SharedGuard&) = delete;
    };
};

// 工具函数：自动选择最优的锁管理器
template<typename Mutex>
using UniqueGuard = typename Mutex::UniqueGuard;

template<typename Mutex>
using SharedGuard = typename Mutex::SharedGuard;

// 对于没有内嵌Guard类型的互斥量，提供通用Guard
template<typename Mutex>
class GenericUniqueGuard {
public:
    explicit GenericUniqueGuard(Mutex& mutex) : mutex_(mutex) {
        mutex_.lock();
    }
    ~GenericUniqueGuard() {
        mutex_.unlock();
    }
    GenericUniqueGuard(const GenericUniqueGuard&) = delete;
    GenericUniqueGuard& operator=(const GenericUniqueGuard&) = delete;
private:
    Mutex& mutex_;
};

template<typename Mutex>
class GenericSharedGuard {
public:
    explicit GenericSharedGuard(Mutex& mutex) : mutex_(mutex) {
        mutex_.lock_shared();
    }
    ~GenericSharedGuard() {
        mutex_.unlock_shared();
    }
    GenericSharedGuard(const GenericSharedGuard&) = delete;
    GenericSharedGuard& operator=(const GenericSharedGuard&) = delete;
private:
    Mutex& mutex_;
};

#endif // THREAD_SAFE_LOCK_H