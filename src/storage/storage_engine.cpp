#include "storage/storage_engine.h"
#include <sstream>
#include <cstring>
#include <algorithm>
#include <cctype>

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

    // 安全检查：至少需要2个字节来存储字段数量
    if (length < sizeof(uint16_t)) {
        return record;
    }

    // 读取字段数量
    uint16_t field_count;
    memcpy(&field_count, data + offset, sizeof(field_count));
    offset += sizeof(field_count);

    // 安全检查：字段数量不应该过大
    if (field_count > 100) {  // 合理的上限
        return record;
    }

    // 读取每个字段
    for (uint16_t i = 0; i < field_count; ++i) {
        // 检查是否还有足够的数据读取类型
        if (offset >= length) {
            break;
        }

        // 读取数据类型
        uint8_t type_byte = data[offset];
        DataType type = static_cast<DataType>(type_byte);
        offset++;

        Value value;
        value.type = type;

        bool success = false;

        switch (type) {
            case DataType::INTEGER:
                if (offset + sizeof(int32_t) <= length) {
                    memcpy(&value.int_val, data + offset, sizeof(int32_t));
                    offset += sizeof(int32_t);
                    success = true;
                }
                break;
            case DataType::BOOLEAN:
                if (offset < length) {
                    value.bool_val = (data[offset] != 0);
                    offset++;
                    success = true;
                }
                break;
            case DataType::VARCHAR:
                if (offset + sizeof(uint16_t) <= length) {
                    uint16_t str_len;
                    memcpy(&str_len, data + offset, sizeof(uint16_t));
                    offset += sizeof(uint16_t);

                    // 检查字符串长度是否合理
                    if (str_len <= 1000 && offset + str_len <= length) {
                        if (str_len > 0) {
                            value.str_val = std::string(reinterpret_cast<const char*>(data + offset), str_len);
                        } else {
                            value.str_val = "";
                        }
                        offset += str_len;
                        success = true;
                    }
                }
                break;
            default:
                // 未知类型，跳过此字段
                break;
        }

        if (success) {
            record.values.push_back(value);
        } else {
            // 如果反序列化失败，停止处理
            break;
        }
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

    uint16_t record_size = static_cast<uint16_t>(serialized_record.size());
    uint16_t required_space = record_size + sizeof(SlotInfo);

    // 检查是否有足够空间
    if (header->free_space_size < required_space) {
        return false;
    }

    // 简化布局：页头 + 槽位数组 + 空隙 + 记录（从页末向前）
    // 记录从页面末尾向前存储
    uint16_t current_records_end = PAGE_SIZE;

    // 如果已有记录，找到当前记录区域的结束位置
    SlotInfo* slots = GetSlotArray(page);
    for (uint16_t i = 0; i < header->slot_count; ++i) {
        if (slots[i].offset < current_records_end) {
            current_records_end = slots[i].offset;
        }
    }

    // 新记录的位置
    uint16_t new_record_offset = current_records_end - record_size;

    // 检查是否与槽位数组冲突
    uint16_t slots_end = sizeof(PageHeader) + (header->slot_count + 1) * sizeof(SlotInfo);
    if (new_record_offset < slots_end) {
        return false;  // 空间不足
    }

    // 复制记录数据
    memcpy(page->data + new_record_offset, serialized_record.data(), record_size);

    // 添加新槽位
    slots[header->slot_count] = SlotInfo(new_record_offset, record_size);
    header->slot_count++;

    // 更新空闲空间（简化计算）
    header->free_space_size = new_record_offset - slots_end;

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
    // 转换表名为大写以保持一致性
    std::string upper_table_name = table_name;
    std::transform(upper_table_name.begin(), upper_table_name.end(), upper_table_name.begin(), ::toupper);

    auto it = table_metadata_.find(upper_table_name);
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

    // 转换表名为大写以保持一致性
    std::string upper_table_name = table_name;
    std::transform(upper_table_name.begin(), upper_table_name.end(), upper_table_name.begin(), ::toupper);

    auto it = table_metadata_.find(upper_table_name);
    if (it == table_metadata_.end()) {
        return results;  // 表不存在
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
    // 转换表名为大写以保持一致性
    std::string upper_table_name = table_name;
    std::transform(upper_table_name.begin(), upper_table_name.end(), upper_table_name.begin(), ::toupper);

    auto it = table_metadata_.find(upper_table_name);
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
    // 转换表名为大写以保持一致性
    std::string upper_table_name = table_name;
    std::transform(upper_table_name.begin(), upper_table_name.end(), upper_table_name.begin(), ::toupper);

    // 检查表是否已存在
    if (table_metadata_.find(upper_table_name) != table_metadata_.end()) {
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

    // 记录表元数据（使用大写表名）
    table_metadata_[upper_table_name] = TableMetadata(page_id);

    return true;
}

bool StorageEngine::DropTableStorage(const std::string& table_name) {
    // 转换表名为大写以保持一致性
    std::string upper_table_name = table_name;
    std::transform(upper_table_name.begin(), upper_table_name.end(), upper_table_name.begin(), ::toupper);

    auto it = table_metadata_.find(upper_table_name);
    if (it == table_metadata_.end()) {
        return false;
    }

    // 简化实现：只是从元数据中移除表
    // 在完整实现中，这里应该释放表占用的所有页
    table_metadata_.erase(it);

    return true;
}

} // namespace misql