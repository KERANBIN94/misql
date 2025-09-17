#pragma once

#include "storage/buffer_pool.h"
#include "catalog/table_info.h"
#include "common/types.h"
#include <vector>
#include <unordered_map>
#include <cstdint>

namespace misql {

// 页头结构
struct PageHeader {
    uint16_t slot_count;        // 槽位数量
    uint16_t free_space_start;  // 空闲空间起始位置
    uint16_t free_space_size;   // 空闲空间大小

    PageHeader() : slot_count(0), free_space_start(sizeof(PageHeader)),
                   free_space_size(PAGE_SIZE - sizeof(PageHeader)) {}
};

// 槽位信息
struct SlotInfo {
    uint16_t offset;    // 记录在页中的偏移
    uint16_t length;    // 记录长度
    bool is_deleted;    // 是否已删除

    SlotInfo() : offset(0), length(0), is_deleted(false) {}
    SlotInfo(uint16_t off, uint16_t len) : offset(off), length(len), is_deleted(false) {}
};

// 表元数据（用于记录表的第一个页ID）
struct TableMetadata {
    PageId first_page_id;
    uint32_t record_count;

    TableMetadata() : first_page_id(INVALID_PAGE_ID), record_count(0) {}
    TableMetadata(PageId page_id) : first_page_id(page_id), record_count(0) {}
};

// 存储引擎
class StorageEngine {
private:
    BufferPool* buffer_pool_;
    std::unordered_map<std::string, TableMetadata> table_metadata_;

    // 序列化记录到字节数组
    std::vector<uint8_t> SerializeRecord(const Record& record);

    // 从字节数组反序列化记录
    Record DeserializeRecord(const uint8_t* data, size_t length);

    // 在页中插入记录
    bool InsertRecordInPage(Page* page, const std::vector<uint8_t>& serialized_record);

    // 从页中读取所有记录
    std::vector<Record> ReadRecordsFromPage(Page* page);

    // 获取页头信息
    PageHeader* GetPageHeader(Page* page);

    // 获取槽位数组
    SlotInfo* GetSlotArray(Page* page);

public:
    explicit StorageEngine(BufferPool* buffer_pool);

    // 插入记录
    bool InsertRecord(const std::string& table_name, const Record& record);

    // 扫描表
    std::vector<Record> ScanTable(const std::string& table_name);

    // 删除记录
    bool DeleteRecords(const std::string& table_name);

    // 创建表的存储空间
    bool CreateTableStorage(const std::string& table_name);

    // 删除表的存储空间
    bool DropTableStorage(const std::string& table_name);
};

} // namespace misql