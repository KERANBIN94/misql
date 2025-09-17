#pragma once

#include "common/types.h"
#include <string>
#include <fstream>
#include <memory>
#include <unordered_map>
#include <cstring>

namespace misql {

// 页结构
struct Page {
    PageId page_id;
    char data[PAGE_SIZE];
    bool is_dirty;
    
    Page(PageId id) : page_id(id), is_dirty(false) {
        memset(data, 0, PAGE_SIZE);
    }
};

// 页管理器
class PageManager {
private:
    std::string db_file_path_;
    std::fstream db_file_;
    PageId next_page_id_;
    std::unordered_map<PageId, bool> allocated_pages_;
    
    bool OpenFile();
    void CloseFile();
    
public:
    explicit PageManager(const std::string& db_file_path);
    ~PageManager();
    
    // 分配新页
    PageId AllocatePage();
    
    // 释放页
    bool DeallocatePage(PageId page_id);
    
    // 读取页
    bool ReadPage(PageId page_id, Page& page);
    
    // 写入页
    bool WritePage(const Page& page);
    
    // 检查页是否已分配
    bool IsPageAllocated(PageId page_id) const;
    
    // 获取统计信息
    size_t GetAllocatedPageCount() const { return allocated_pages_.size(); }
    PageId GetNextPageId() const { return next_page_id_; }
    
    // 刷新所有脏页到磁盘
    bool FlushAll();
    
    // 关闭数据库文件
    void Close();
};

} // namespace misql