#include "storage/storage_engine.h"
#include <sstream>
#include <cstring>
#include <algorithm>

namespace misql {

StorageEngine::StorageEngine(BufferPool* buffer_pool) : buffer_pool_(buffer_pool) {}

std::vector<uint8_t> StorageEngine::SerializeRecord(const Record& record) {
    std::vector<uint8_t> data;

    // 写入字段数量
    uint16_t field_count = static_cast<uint16_t>(record.values.size());
    data.insert(data.end(), reinterpret_cast<const uint8_t*>(&field_count),
                reinterpret_cast<const uint8_t*>(&field_count) + sizeof(field_count));

    // 为每个字段写入类型和值
    for (const auto& value : record.values) {
        // 写入数据类型
        uint8_t type = static_cast<uint8_t>(value.type);
        data.push_back(type);

        switch (value.type) {
            case DataType::INTEGER:
                data.insert(data.end(), reinterpret_cast<const uint8_t*>(&value.int_val),
                           reinterpret_cast<const uint8_t*>(&value.int_val) + sizeof(value.int_val));
                break;
            case DataType::BOOLEAN:
                data.push_back(value.bool_val ? 1 : 0);
                break;
            case DataType::VARCHAR: {
                // 写入字符串长度
                uint16_t str_len = static_cast<uint16_t>(value.str_val.length());
                data.insert(data.end(), reinterpret_cast<const uint8_t*>(&str_len),
                           reinterpret_cast<const uint8_t*>(&str_len) + sizeof(str_len));
                // 写入字符串内容
                data.insert(data.end(), value.str_val.begin(), value.str_val.end());
                break;
            }
            default:
                break;
        }
    }

    return data;
}

Record StorageEngine::DeserializeRecord(const uint8_t* data, size_t length) {
    Record record;
    size_t offset = 0;

    if (offset + sizeof(uint16_t) > length) return record;

    // 读取字段数量
    uint16_t field_count;
    memcpy(&field_count, data + offset, sizeof(field_count));
    offset += sizeof(field_count);

    // 读取每个字段
    for (uint16_t i = 0; i < field_count && offset < length; ++i) {
        if (offset >= length) break;

        // 读取数据类型
        DataType type = static_cast<DataType>(data[offset]);
        offset++;

        Value value;
        value.type = type;

        switch (type) {
            case DataType::INTEGER:
                if (offset + sizeof(int32_t) <= length) {
                    memcpy(&value.int_val, data + offset, sizeof(value.int_val));
                    offset += sizeof(value.int_val);
                }
                break;
            case DataType::BOOLEAN:
                if (offset < length) {
                    value.bool_val = (data[offset] != 0);
                    offset++;
                }
                break;
            case DataType::VARCHAR:
                if (offset + sizeof(uint16_t) <= length) {
                    uint16_t str_len;
                    memcpy(&str_len, data + offset, sizeof(str_len));
                    offset += sizeof(str_len);

                    if (offset + str_len <= length) {
                        value.str_val = std::string(reinterpret_cast<const char*>(data + offset), str_len);
                        offset += str_len;
                    }
                }
                break;
            default:
                break;
        }

        record.values.push_back(value);
    }

    return record;
}

PageHeader* StorageEngine::GetPageHeader(Page* page) {
    return reinterpret_cast<PageHeader*>(page->data);
}

SlotInfo* StorageEngine::GetSlotArray(Page* page) {
    return reinterpret_cast<SlotInfo*>(page->data + sizeof(PageHeader));
}

bool StorageEngine::InsertRecordInPage(Page* page, const std::vector<uint8_t>& serialized_record) {
    PageHeader* header = GetPageHeader(page);
    SlotInfo* slots = GetSlotArray(page);

    uint16_t record_size = static_cast<uint16_t>(serialized_record.size());
    uint16_t slot_array_size = header->slot_count * sizeof(SlotInfo);
    uint16_t required_space = record_size + sizeof(SlotInfo);

    // 检查是否有足够空间
    if (header->free_space_size < required_space) {
        return false;
    }

    // 计算新记录的位置（从页末尾向前分配）
    uint16_t record_offset = static_cast<uint16_t>(PAGE_SIZE - slot_array_size - (header->slot_count + 1) * sizeof(SlotInfo) - record_size);

    // 复制记录数据
    memcpy(page->data + record_offset, serialized_record.data(), record_size);

    // 添加新槽位
    slots[header->slot_count] = SlotInfo(record_offset, record_size);
    header->slot_count++;
    header->free_space_size -= required_space;

    return true;
}

std::vector<Record> StorageEngine::ReadRecordsFromPage(Page* page) {
    std::vector<Record> records;
    PageHeader* header = GetPageHeader(page);
    SlotInfo* slots = GetSlotArray(page);

    for (uint16_t i = 0; i < header->slot_count; ++i) {
        if (!slots[i].is_deleted && slots[i].offset < PAGE_SIZE && slots[i].length > 0) {
            const uint8_t* record_data = reinterpret_cast<const uint8_t*>(page->data + slots[i].offset);
            Record record = DeserializeRecord(record_data, slots[i].length);
            records.push_back(record);
        }
    }

    return records;
}

bool StorageEngine::InsertRecord(const std::string& table_name, const Record& record) {
    auto it = table_metadata_.find(table_name);
    if (it == table_metadata_.end()) {
        return false; // 表不存在
    }

    auto serialized = SerializeRecord(record);

    // 尝试在现有页中插入
    PageId current_page_id = it->second.first_page_id;
    while (current_page_id != INVALID_PAGE_ID) {
        Page* page = buffer_pool_->GetPage(current_page_id);
        if (!page) break;

        if (InsertRecordInPage(page, serialized)) {
            page->is_dirty = true;
            buffer_pool_->UnpinPage(current_page_id, true);
            it->second.record_count++;
            return true;
        }

        buffer_pool_->UnpinPage(current_page_id, false);
        // 简化实现：只使用第一页
        break;
    }

    // 如果无法插入，分配新页
    PageId new_page_id;
    Page* new_page = buffer_pool_->NewPage(new_page_id);
    if (!new_page) return false;

    // 初始化页头
    PageHeader* header = GetPageHeader(new_page);
    *header = PageHeader();

    if (InsertRecordInPage(new_page, serialized)) {
        new_page->is_dirty = true;
        buffer_pool_->UnpinPage(new_page_id, true);
        it->second.record_count++;
        return true;
    }

    buffer_pool_->UnpinPage(new_page_id, false);
    return false;
}

std::vector<Record> StorageEngine::ScanTable(const std::string& table_name) {
    std::vector<Record> results;

    auto it = table_metadata_.find(table_name);
    if (it == table_metadata_.end()) {
        return results; // 表不存在
    }

    // 扫描表的所有页
    PageId current_page_id = it->second.first_page_id;
    while (current_page_id != INVALID_PAGE_ID) {
        Page* page = buffer_pool_->GetPage(current_page_id);
        if (!page) break;

        auto page_records = ReadRecordsFromPage(page);
        results.insert(results.end(), page_records.begin(), page_records.end());

        buffer_pool_->UnpinPage(current_page_id, false);
        // 简化实现：只扫描第一页
        break;
    }

    return results;
}

bool StorageEngine::DeleteRecords(const std::string& table_name) {
    auto it = table_metadata_.find(table_name);
    if (it == table_metadata_.end()) {
        return false; // 表不存在
    }

    // 简化实现：标记第一页的所有记录为删除
    PageId page_id = it->second.first_page_id;
    if (page_id != INVALID_PAGE_ID) {
        Page* page = buffer_pool_->GetPage(page_id);
        if (page) {
            PageHeader* header = GetPageHeader(page);
            SlotInfo* slots = GetSlotArray(page);

            // 标记所有槽位为删除
            for (uint16_t i = 0; i < header->slot_count; ++i) {
                slots[i].is_deleted = true;
            }

            page->is_dirty = true;
            buffer_pool_->UnpinPage(page_id, true);
            it->second.record_count = 0;
            return true;
        }
    }

    return false;
}

bool StorageEngine::CreateTableStorage(const std::string& table_name) {
    // 检查表是否已存在
    if (table_metadata_.find(table_name) != table_metadata_.end()) {
        return false;
    }

    // 分配新页作为表的第一页
    PageId page_id;
    Page* page = buffer_pool_->NewPage(page_id);
    if (!page) return false;

    // 初始化页头
    PageHeader* header = GetPageHeader(page);
    *header = PageHeader();

    page->is_dirty = true;
    buffer_pool_->UnpinPage(page_id, true);

    // 记录表元数据
    table_metadata_[table_name] = TableMetadata(page_id);

    return true;
}

bool StorageEngine::DropTableStorage(const std::string& table_name) {
    auto it = table_metadata_.find(table_name);
    if (it == table_metadata_.end()) {
        return false;
    }

    // 简化实现：只是从元数据中移除表
    // 在完整实现中，这里应该释放表占用的所有页
    table_metadata_.erase(it);

    return true;
}

} // namespace misql