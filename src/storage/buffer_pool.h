#pragma once

#include "storage/page_manager.h"
#include "common/types.h"
#include <unordered_map>
#include <list>
#include <memory>
#include <mutex>

namespace misql {

// 缓冲池帧
struct BufferFrame {
    Page page;
    bool is_pinned;
    int pin_count;
    
    BufferFrame(PageId page_id) : page(page_id), is_pinned(false), pin_count(0) {}
};

// LRU缓冲池管理器
class BufferPool {
private:
    size_t pool_size_;
    PageManager* page_manager_;
    
    // 缓冲帧存储
    std::vector<std::unique_ptr<BufferFrame>> frames_;
    
    // LRU链表 (最近使用的在前面)
    std::list<size_t> lru_list_;
    
    // 页ID到帧索引的映射
    std::unordered_map<PageId, size_t> page_to_frame_;
    
    // 帧索引到LRU链表位置的映射
    std::unordered_map<size_t, std::list<size_t>::iterator> frame_to_lru_;
    
    // 空闲帧列表
    std::list<size_t> free_frames_;
    
    // 线程安全
    std::mutex mutex_;
    
    // 统计信息
    size_t cache_hits_;
    size_t cache_misses_;
    
    // 内部方法
    size_t FindVictimFrame();
    bool FlushFrame(size_t frame_index);
    void UpdateLRU(size_t frame_index);
    
public:
    BufferPool(size_t pool_size, PageManager* page_manager);
    ~BufferPool();
    
    // 获取页（如果不在缓冲池中则从磁盘加载）
    Page* GetPage(PageId page_id);
    
    // 释放页（减少引用计数）
    bool UnpinPage(PageId page_id, bool is_dirty = false);
    
    // 刷新页到磁盘
    bool FlushPage(PageId page_id);
    
    // 刷新所有脏页
    bool FlushAll();
    
    // 创建新页
    Page* NewPage(PageId& page_id);
    
    // 删除页
    bool DeletePage(PageId page_id);
    
    // 获取统计信息
    size_t GetCacheHits() const { return cache_hits_; }
    size_t GetCacheMisses() const { return cache_misses_; }
    double GetHitRatio() const {
        size_t total = cache_hits_ + cache_misses_;
        return total > 0 ? static_cast<double>(cache_hits_) / total : 0.0;
    }
    
    // 获取缓冲池状态
    size_t GetPoolSize() const { return pool_size_; }
    size_t GetFreeFrameCount() const { return free_frames_.size(); }
    
    void PrintStats() const;
};

} // namespace misql