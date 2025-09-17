#include "storage/page_manager.h"
#include <iostream>
#include <cstring>

namespace misql {

PageManager::PageManager(const std::string& db_file_path) 
    : db_file_path_(db_file_path), next_page_id_(0) {
    if (!OpenFile()) {
        std::cerr << "Failed to open database file: " << db_file_path_ << std::endl;
    }
}

PageManager::~PageManager() {
    Close();
}

bool PageManager::OpenFile() {
    // 尝试打开现有文件
    db_file_.open(db_file_path_, std::ios::in | std::ios::out | std::ios::binary);
    
    if (!db_file_.is_open()) {
        // 如果文件不存在，创建新文件
        db_file_.clear();
        db_file_.open(db_file_path_, std::ios::out | std::ios::binary);
        if (!db_file_.is_open()) {
            return false;
        }
        db_file_.close();
        
        // 重新以读写模式打开
        db_file_.open(db_file_path_, std::ios::in | std::ios::out | std::ios::binary);
        if (!db_file_.is_open()) {
            return false;
        }
    }
    
    // 如果文件存在，读取元数据
    db_file_.seekg(0, std::ios::end);
    std::streampos file_size = db_file_.tellg();
    
    if (file_size > 0) {
        // 计算已有的页数
        next_page_id_ = static_cast<PageId>(file_size / PAGE_SIZE);
        
        // 标记所有现有页为已分配
        for (PageId i = 0; i < next_page_id_; ++i) {
            allocated_pages_[i] = true;
        }
    }
    
    return true;
}

void PageManager::CloseFile() {
    if (db_file_.is_open()) {
        db_file_.close();
    }
}

PageId PageManager::AllocatePage() {
    PageId page_id = next_page_id_++;
    allocated_pages_[page_id] = true;
    
    // 扩展文件大小
    db_file_.seekp(0, std::ios::end);
    char zero_page[PAGE_SIZE];
    memset(zero_page, 0, PAGE_SIZE);
    db_file_.write(zero_page, PAGE_SIZE);
    db_file_.flush();
    
    return page_id;
}

bool PageManager::DeallocatePage(PageId page_id) {
    auto it = allocated_pages_.find(page_id);
    if (it != allocated_pages_.end()) {
        allocated_pages_.erase(it);
        return true;
    }
    return false;
}

bool PageManager::ReadPage(PageId page_id, Page& page) {
    if (!IsPageAllocated(page_id)) {
        return false;
    }
    
    // 计算页在文件中的偏移量
    std::streampos offset = static_cast<std::streampos>(page_id) * PAGE_SIZE;
    
    db_file_.seekg(offset);
    if (db_file_.fail()) {
        return false;
    }
    
    db_file_.read(page.data, PAGE_SIZE);
    if (db_file_.fail()) {
        return false;
    }
    
    page.page_id = page_id;
    page.is_dirty = false;
    
    return true;
}

bool PageManager::WritePage(const Page& page) {
    if (!IsPageAllocated(page.page_id)) {
        return false;
    }
    
    // 计算页在文件中的偏移量
    std::streampos offset = static_cast<std::streampos>(page.page_id) * PAGE_SIZE;
    
    db_file_.seekp(offset);
    if (db_file_.fail()) {
        return false;
    }
    
    db_file_.write(page.data, PAGE_SIZE);
    if (db_file_.fail()) {
        return false;
    }
    
    db_file_.flush();
    return true;
}

bool PageManager::IsPageAllocated(PageId page_id) const {
    return allocated_pages_.find(page_id) != allocated_pages_.end();
}

bool PageManager::FlushAll() {
    if (db_file_.is_open()) {
        db_file_.flush();
        return true;
    }
    return false;
}

void PageManager::Close() {
    FlushAll();
    CloseFile();
}

} // namespace misql