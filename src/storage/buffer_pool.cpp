#include "storage/buffer_pool.h"
#include <iostream>
#include <algorithm>

namespace misql {

BufferPool::BufferPool(size_t pool_size, PageManager* page_manager)
    : pool_size_(pool_size), page_manager_(page_manager), cache_hits_(0), cache_misses_(0) {
    
    // 初始化缓冲帧
    frames_.reserve(pool_size_);
    for (size_t i = 0; i < pool_size_; ++i) {
        frames_.push_back(std::make_unique<BufferFrame>(INVALID_PAGE_ID));
        free_frames_.push_back(i);
    }
}

BufferPool::~BufferPool() {
    FlushAll();
}

Page* BufferPool::GetPage(PageId page_id) {
    std::lock_guard<std::mutex> lock(mutex_);
    
    // 检查页是否已经在缓冲池中
    auto it = page_to_frame_.find(page_id);
    if (it != page_to_frame_.end()) {
        // 缓存命中
        cache_hits_++;
        size_t frame_index = it->second;
        BufferFrame* frame = frames_[frame_index].get();
        
        frame->pin_count++;
        frame->is_pinned = true;
        
        // 更新LRU
        UpdateLRU(frame_index);
        
        return &frame->page;
    }
    
    // 缓存未命中
    cache_misses_++;
    
    // 查找空闲帧或选择牺牲帧
    size_t frame_index;
    if (!free_frames_.empty()) {
        frame_index = free_frames_.front();
        free_frames_.pop_front();
    } else {
        frame_index = FindVictimFrame();
        if (frame_index == static_cast<size_t>(-1)) {
            // 没有可用的帧
            return nullptr;
        }
        
        // 如果牺牲帧是脏的，先刷新到磁盘
        if (!FlushFrame(frame_index)) {
            return nullptr;
        }
        
        // 从映射中移除旧页
        BufferFrame* old_frame = frames_[frame_index].get();
        if (old_frame->page.page_id != INVALID_PAGE_ID) {
            page_to_frame_.erase(old_frame->page.page_id);
        }
    }
    
    // 加载新页到帧中
    BufferFrame* frame = frames_[frame_index].get();
    frame->page.page_id = page_id;
    frame->pin_count = 1;
    frame->is_pinned = true;
    
    // 从磁盘读取页
    if (!page_manager_->ReadPage(page_id, frame->page)) {
        // 如果页不存在，创建新页
        frame->page.page_id = page_id;
        memset(frame->page.data, 0, PAGE_SIZE);
        frame->page.is_dirty = false;
    }
    
    // 更新映射
    page_to_frame_[page_id] = frame_index;
    
    // 更新LRU
    UpdateLRU(frame_index);
    
    return &frame->page;
}

bool BufferPool::UnpinPage(PageId page_id, bool is_dirty) {
    std::lock_guard<std::mutex> lock(mutex_);
    
    auto it = page_to_frame_.find(page_id);
    if (it == page_to_frame_.end()) {
        return false;
    }
    
    size_t frame_index = it->second;
    BufferFrame* frame = frames_[frame_index].get();
    
    if (frame->pin_count <= 0) {
        return false;
    }
    
    frame->pin_count--;
    if (frame->pin_count == 0) {
        frame->is_pinned = false;
    }
    
    if (is_dirty) {
        frame->page.is_dirty = true;
    }
    
    return true;
}

bool BufferPool::FlushPage(PageId page_id) {
    std::lock_guard<std::mutex> lock(mutex_);
    
    auto it = page_to_frame_.find(page_id);
    if (it == page_to_frame_.end()) {
        return false;
    }
    
    size_t frame_index = it->second;
    return FlushFrame(frame_index);
}

bool BufferPool::FlushAll() {
    std::lock_guard<std::mutex> lock(mutex_);
    
    bool success = true;
    for (size_t i = 0; i < pool_size_; ++i) {
        BufferFrame* frame = frames_[i].get();
        if (frame->page.page_id != INVALID_PAGE_ID && frame->page.is_dirty) {
            if (!FlushFrame(i)) {
                success = false;
            }
        }
    }
    
    return success;
}

Page* BufferPool::NewPage(PageId& page_id) {
    // 分配新页
    page_id = page_manager_->AllocatePage();
    
    // 获取页到缓冲池
    Page* page = GetPage(page_id);
    if (page) {
        // 清空页内容
        memset(page->data, 0, PAGE_SIZE);
        page->is_dirty = true;
    }
    
    return page;
}

bool BufferPool::DeletePage(PageId page_id) {
    std::lock_guard<std::mutex> lock(mutex_);
    
    // 从缓冲池中移除页
    auto it = page_to_frame_.find(page_id);
    if (it != page_to_frame_.end()) {
        size_t frame_index = it->second;
        BufferFrame* frame = frames_[frame_index].get();
        
        if (frame->is_pinned) {
            return false; // 页正在使用中
        }
        
        // 从LRU中移除
        auto lru_it = frame_to_lru_.find(frame_index);
        if (lru_it != frame_to_lru_.end()) {
            lru_list_.erase(lru_it->second);
            frame_to_lru_.erase(lru_it);
        }
        
        // 重置帧
        frame->page.page_id = INVALID_PAGE_ID;
        frame->page.is_dirty = false;
        frame->pin_count = 0;
        frame->is_pinned = false;
        
        // 添加到空闲列表
        free_frames_.push_back(frame_index);
        
        // 从映射中移除
        page_to_frame_.erase(it);
    }
    
    // 从页管理器中释放页
    return page_manager_->DeallocatePage(page_id);
}

size_t BufferPool::FindVictimFrame() {
    // 从LRU链表末尾开始查找未被固定的帧
    for (auto it = lru_list_.rbegin(); it != lru_list_.rend(); ++it) {
        size_t frame_index = *it;
        BufferFrame* frame = frames_[frame_index].get();
        
        if (!frame->is_pinned) {
            return frame_index;
        }
    }
    
    return static_cast<size_t>(-1); // 没有找到可用的牺牲帧
}

bool BufferPool::FlushFrame(size_t frame_index) {
    BufferFrame* frame = frames_[frame_index].get();
    
    if (frame->page.page_id == INVALID_PAGE_ID) {
        return true;
    }
    
    if (frame->page.is_dirty) {
        if (!page_manager_->WritePage(frame->page)) {
            return false;
        }
        frame->page.is_dirty = false;
    }
    
    return true;
}

void BufferPool::UpdateLRU(size_t frame_index) {
    // 如果帧已经在LRU链表中，先移除
    auto it = frame_to_lru_.find(frame_index);
    if (it != frame_to_lru_.end()) {
        lru_list_.erase(it->second);
    }
    
    // 将帧添加到LRU链表头部
    lru_list_.push_front(frame_index);
    frame_to_lru_[frame_index] = lru_list_.begin();
}

void BufferPool::PrintStats() const {
    std::cout << "Buffer Pool Statistics:\n";
    std::cout << "  Pool Size: " << pool_size_ << "\n";
    std::cout << "  Cache Hits: " << cache_hits_ << "\n";
    std::cout << "  Cache Misses: " << cache_misses_ << "\n";
    std::cout << "  Hit Ratio: " << (GetHitRatio() * 100) << "%\n";
    std::cout << "  Free Frames: " << free_frames_.size() << "\n";
}

} // namespace misql