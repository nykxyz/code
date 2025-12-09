#ifndef L2_SNAPSHOT_SHM_H
#define L2_SNAPSHOT_SHM_H

#include <atomic>
#include <cstdint>
#include <cstring>
#include <array>
#include <memory>
#include <optional>

/**
 * @brief L2 行情快照数据结构
 * 
 * 该结构体代表 Level 2 市场行情数据字段
 */
struct NDMarketDataField {
    char InstrumentID[32];      // 合约代码
    char ExchangeID[16];        // 交易所代码
    char ExchangeTime[24];      // 交易所时间 (用于判断是否已初始化)
    double LastPrice;           // 最新价
    double PreSettlementPrice;  // 昨结算价
    double PreClosePrice;       // 昨收盘价
    double OpenPrice;           // 今开盘价
    double HighestPrice;        // 最高价
    double LowestPrice;         // 最低价
    double Volume;              // 成交量
    double Turnover;            // 成交额
    double OpenInterest;        // 持仓量
    double BidPrice1;           // 买一价
    double BidVolume1;          // 买一量
    double AskPrice1;           // 卖一价
    double AskVolume1;          // 卖一量
    int64_t UpdateMillisec;     // 更新毫秒数
    
    // 默认构造函数 - 初始化所有字段
    NDMarketDataField() noexcept {
        std::memset(this, 0, sizeof(NDMarketDataField));
    }
    
    // 检查 ExchangeTime 是否已初始化
    bool isInitialized() const noexcept {
        return ExchangeTime[0] != '\0';
    }
    
    // 拷贝构造函数
    NDMarketDataField(const NDMarketDataField& other) noexcept {
        std::memcpy(this, &other, sizeof(NDMarketDataField));
    }
    
    // 拷贝赋值运算符
    NDMarketDataField& operator=(const NDMarketDataField& other) noexcept {
        if (this != &other) {
            std::memcpy(this, &other, sizeof(NDMarketDataField));
        }
        return *this;
    }
};

/**
 * @brief 预分配内存池，用于管理 NDMarketDataField 对象的生命周期
 * 
 * 采用双缓冲策略，每个槽位有两个预分配的缓冲区
 * 避免动态内存分配，降低内存碎片化
 */
template<size_t NumSlots>
class MarketDataPool {
public:
    // 每个槽位有两个缓冲区用于双缓冲
    static constexpr size_t BUFFERS_PER_SLOT = 2;
    
private:
    // 预分配的缓冲区，缓存行对齐以避免伪共享
    struct alignas(64) SlotBuffers {
        NDMarketDataField buffers[BUFFERS_PER_SLOT];
        std::atomic<size_t> activeIndex{0};  // 当前活跃缓冲区索引
    };
    
    std::array<SlotBuffers, NumSlots> slots_;
    
public:
    MarketDataPool() = default;
    
    /**
     * @brief 获取指定槽位的下一个可写缓冲区
     * @param slotIdx 槽位索引
     * @return 指向可写缓冲区的指针
     */
    NDMarketDataField* getWriteBuffer(size_t slotIdx) noexcept {
        if (slotIdx >= NumSlots) return nullptr;
        
        auto& slot = slots_[slotIdx];
        // 获取非活跃的缓冲区用于写入
        size_t currentActive = slot.activeIndex.load(std::memory_order_acquire);
        size_t writeIdx = (currentActive + 1) % BUFFERS_PER_SLOT;
        return &slot.buffers[writeIdx];
    }
    
    /**
     * @brief 获取指定槽位当前活跃的缓冲区（用于读取）
     * @param slotIdx 槽位索引
     * @return 指向活跃缓冲区的指针
     */
    NDMarketDataField* getActiveBuffer(size_t slotIdx) noexcept {
        if (slotIdx >= NumSlots) return nullptr;
        
        auto& slot = slots_[slotIdx];
        size_t activeIdx = slot.activeIndex.load(std::memory_order_acquire);
        return &slot.buffers[activeIdx];
    }
    
    /**
     * @brief 切换指定槽位的活跃缓冲区（原子操作）
     * @param slotIdx 槽位索引
     */
    void swapActive(size_t slotIdx) noexcept {
        if (slotIdx >= NumSlots) return;
        
        auto& slot = slots_[slotIdx];
        size_t currentActive = slot.activeIndex.load(std::memory_order_acquire);
        size_t newActive = (currentActive + 1) % BUFFERS_PER_SLOT;
        slot.activeIndex.store(newActive, std::memory_order_release);
    }
    
    constexpr size_t numSlots() const noexcept { return NumSlots; }
};

/**
 * @brief L2 快照共享内存管理器
 * 
 * 使用原子指针交换实现无锁的线程安全读写
 * - 写入时：准备新数据 → 原子交换指针
 * - 读取时：原子加载指针 → 访问数据
 * 
 * @tparam NumSlots 槽位数量（合约数量）
 */
template<size_t NumSlots = 1024>
class L2SnapshotShm {
public:
    // 公开内部类型以便测试
    using DataType = NDMarketDataField;
    using PoolType = MarketDataPool<NumSlots>;
    
private:
    // 内存池，预分配所有缓冲区
    PoolType pool_;
    
    // 每个槽位维护一个原子指针，指向当前有效的数据
    // 使用 alignas(64) 避免伪共享
    struct alignas(64) AtomicSlot {
        std::atomic<NDMarketDataField*> ptr{nullptr};
    };
    std::array<AtomicSlot, NumSlots> records_;
    
public:
    L2SnapshotShm() {
        // 初始化所有槽位指针为 nullptr
        for (auto& slot : records_) {
            slot.ptr.store(nullptr, std::memory_order_relaxed);
        }
    }
    
    // 禁用拷贝
    L2SnapshotShm(const L2SnapshotShm&) = delete;
    L2SnapshotShm& operator=(const L2SnapshotShm&) = delete;
    
    // 允许移动
    L2SnapshotShm(L2SnapshotShm&&) = default;
    L2SnapshotShm& operator=(L2SnapshotShm&&) = default;
    
    /**
     * @brief 原子写入快照到共享内存
     * 
     * 实现步骤：
     * 1. 获取该槽位的非活跃缓冲区
     * 2. 将新数据拷贝到非活跃缓冲区
     * 3. 原子交换指针，使新缓冲区变为活跃
     * 
     * 该操作完全无锁，线程安全
     * 
     * @param idx 槽位索引
     * @param data 要写入的市场数据
     * @return true 写入成功，false 索引越界或数据无效
     */
    bool writeSnapshotToShm(size_t idx, const NDMarketDataField& data) noexcept {
        if (idx >= NumSlots) {
            return false;
        }
        
        // 检查 ExchangeTime 是否已初始化
        if (!data.isInitialized()) {
            return false;
        }
        
        // Step 1: 获取写缓冲区
        NDMarketDataField* writeBuffer = pool_.getWriteBuffer(idx);
        if (!writeBuffer) {
            return false;
        }
        
        // Step 2: 拷贝数据到写缓冲区（在交换之前，此缓冲区不可见）
        *writeBuffer = data;
        
        // Step 3: 内存屏障确保数据写入完成
        std::atomic_thread_fence(std::memory_order_release);
        
        // Step 4: 切换活跃缓冲区
        pool_.swapActive(idx);
        
        // Step 5: 原子更新指针
        records_[idx].ptr.store(writeBuffer, std::memory_order_release);
        
        return true;
    }
    
    /**
     * @brief 原子读取快照
     * 
     * 原子加载指针后访问数据
     * 由于使用双缓冲，读取期间数据不会被修改
     * 
     * @param idx 槽位索引
     * @return 可选的市场数据副本，如果槽位为空或索引越界返回 nullopt
     */
    std::optional<NDMarketDataField> readSnapshot(size_t idx) const noexcept {
        if (idx >= NumSlots) {
            return std::nullopt;
        }
        
        // 原子加载当前指针
        NDMarketDataField* ptr = records_[idx].ptr.load(std::memory_order_acquire);
        
        if (!ptr) {
            return std::nullopt;
        }
        
        // 返回数据副本
        return *ptr;
    }
    
    /**
     * @brief 原子读取快照到提供的缓冲区
     * 
     * 避免额外的内存分配，直接拷贝到用户提供的缓冲区
     * 
     * @param idx 槽位索引
     * @param outData 输出缓冲区
     * @return true 读取成功，false 槽位为空或索引越界
     */
    bool readSnapshotInto(size_t idx, NDMarketDataField& outData) const noexcept {
        if (idx >= NumSlots) {
            return false;
        }
        
        // 原子加载当前指针
        NDMarketDataField* ptr = records_[idx].ptr.load(std::memory_order_acquire);
        
        if (!ptr) {
            return false;
        }
        
        // 拷贝数据
        outData = *ptr;
        return true;
    }
    
    /**
     * @brief 获取指向当前数据的原始指针（用于零拷贝读取）
     * 
     * 警告：返回的指针可能在下次写入后失效
     * 仅在确保不会发生并发写入时使用
     * 
     * @param idx 槽位索引
     * @return 指向数据的指针，如果为空返回 nullptr
     */
    const NDMarketDataField* getSnapshotPtr(size_t idx) const noexcept {
        if (idx >= NumSlots) {
            return nullptr;
        }
        
        return records_[idx].ptr.load(std::memory_order_acquire);
    }
    
    /**
     * @brief 检查槽位是否已初始化
     * @param idx 槽位索引
     * @return true 已初始化，false 未初始化或索引越界
     */
    bool isSlotInitialized(size_t idx) const noexcept {
        if (idx >= NumSlots) {
            return false;
        }
        
        const NDMarketDataField* ptr = records_[idx].ptr.load(std::memory_order_acquire);
        return ptr != nullptr && ptr->isInitialized();
    }
    
    /**
     * @brief 批量写入多个快照
     * 
     * @param startIdx 起始槽位索引
     * @param dataArray 数据数组
     * @param count 数据数量
     * @return 成功写入的数量
     */
    size_t writeSnapshotBatch(size_t startIdx, const NDMarketDataField* dataArray, size_t count) noexcept {
        size_t successCount = 0;
        for (size_t i = 0; i < count; ++i) {
            if (writeSnapshotToShm(startIdx + i, dataArray[i])) {
                ++successCount;
            }
        }
        return successCount;
    }
    
    /**
     * @brief 清除指定槽位的数据
     * @param idx 槽位索引
     * @return true 清除成功，false 索引越界
     */
    bool clearSlot(size_t idx) noexcept {
        if (idx >= NumSlots) {
            return false;
        }
        
        records_[idx].ptr.store(nullptr, std::memory_order_release);
        return true;
    }
    
    /**
     * @brief 清除所有槽位
     */
    void clearAll() noexcept {
        for (size_t i = 0; i < NumSlots; ++i) {
            records_[i].ptr.store(nullptr, std::memory_order_relaxed);
        }
        std::atomic_thread_fence(std::memory_order_release);
    }
    
    /**
     * @brief 获取已初始化的槽位数量
     * @return 已初始化的槽位数量
     */
    size_t getInitializedCount() const noexcept {
        size_t count = 0;
        for (size_t i = 0; i < NumSlots; ++i) {
            if (isSlotInitialized(i)) {
                ++count;
            }
        }
        return count;
    }
    
    /**
     * @brief 获取槽位总数
     * @return 槽位总数
     */
    constexpr size_t numSlots() const noexcept {
        return NumSlots;
    }
};

/**
 * @brief 简化版本：使用动态分配的 L2 快照管理器
 * 
 * 当槽位数量在运行时确定时使用
 */
class DynamicL2SnapshotShm {
public:
    using DataType = NDMarketDataField;
    
private:
    struct alignas(64) Slot {
        // 双缓冲
        NDMarketDataField buffers[2];
        std::atomic<size_t> activeIndex{0};
        std::atomic<NDMarketDataField*> ptr{nullptr};
    };
    
    std::unique_ptr<Slot[]> slots_;
    size_t numSlots_;
    
public:
    explicit DynamicL2SnapshotShm(size_t numSlots) 
        : slots_(std::make_unique<Slot[]>(numSlots))
        , numSlots_(numSlots) {
        // 初始化所有槽位
        for (size_t i = 0; i < numSlots_; ++i) {
            slots_[i].ptr.store(nullptr, std::memory_order_relaxed);
        }
    }
    
    // 禁用拷贝
    DynamicL2SnapshotShm(const DynamicL2SnapshotShm&) = delete;
    DynamicL2SnapshotShm& operator=(const DynamicL2SnapshotShm&) = delete;
    
    // 允许移动
    DynamicL2SnapshotShm(DynamicL2SnapshotShm&&) = default;
    DynamicL2SnapshotShm& operator=(DynamicL2SnapshotShm&&) = default;
    
    /**
     * @brief 原子写入快照到共享内存
     */
    bool writeSnapshotToShm(size_t idx, const NDMarketDataField& data) noexcept {
        if (idx >= numSlots_) {
            return false;
        }
        
        // 检查 ExchangeTime 是否已初始化
        if (!data.isInitialized()) {
            return false;
        }
        
        auto& slot = slots_[idx];
        
        // 获取非活跃缓冲区
        size_t currentActive = slot.activeIndex.load(std::memory_order_acquire);
        size_t writeIdx = (currentActive + 1) % 2;
        
        // 拷贝数据到写缓冲区
        slot.buffers[writeIdx] = data;
        
        // 内存屏障
        std::atomic_thread_fence(std::memory_order_release);
        
        // 切换活跃缓冲区
        slot.activeIndex.store(writeIdx, std::memory_order_release);
        
        // 更新指针
        slot.ptr.store(&slot.buffers[writeIdx], std::memory_order_release);
        
        return true;
    }
    
    /**
     * @brief 原子读取快照
     */
    std::optional<NDMarketDataField> readSnapshot(size_t idx) const noexcept {
        if (idx >= numSlots_) {
            return std::nullopt;
        }
        
        NDMarketDataField* ptr = slots_[idx].ptr.load(std::memory_order_acquire);
        
        if (!ptr) {
            return std::nullopt;
        }
        
        return *ptr;
    }
    
    /**
     * @brief 原子读取快照到提供的缓冲区
     */
    bool readSnapshotInto(size_t idx, NDMarketDataField& outData) const noexcept {
        if (idx >= numSlots_) {
            return false;
        }
        
        NDMarketDataField* ptr = slots_[idx].ptr.load(std::memory_order_acquire);
        
        if (!ptr) {
            return false;
        }
        
        outData = *ptr;
        return true;
    }
    
    /**
     * @brief 获取指向当前数据的原始指针
     */
    const NDMarketDataField* getSnapshotPtr(size_t idx) const noexcept {
        if (idx >= numSlots_) {
            return nullptr;
        }
        
        return slots_[idx].ptr.load(std::memory_order_acquire);
    }
    
    /**
     * @brief 检查槽位是否已初始化
     */
    bool isSlotInitialized(size_t idx) const noexcept {
        if (idx >= numSlots_) {
            return false;
        }
        
        const NDMarketDataField* ptr = slots_[idx].ptr.load(std::memory_order_acquire);
        return ptr != nullptr && ptr->isInitialized();
    }
    
    /**
     * @brief 清除指定槽位
     */
    bool clearSlot(size_t idx) noexcept {
        if (idx >= numSlots_) {
            return false;
        }
        
        slots_[idx].ptr.store(nullptr, std::memory_order_release);
        return true;
    }
    
    /**
     * @brief 清除所有槽位
     */
    void clearAll() noexcept {
        for (size_t i = 0; i < numSlots_; ++i) {
            slots_[i].ptr.store(nullptr, std::memory_order_relaxed);
        }
        std::atomic_thread_fence(std::memory_order_release);
    }
    
    /**
     * @brief 获取槽位总数
     */
    size_t numSlots() const noexcept {
        return numSlots_;
    }
};

#endif // L2_SNAPSHOT_SHM_H
