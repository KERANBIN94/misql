#include "catalog/catalog.h"
#include "storage/storage_engine.h"
#include "storage/page_manager.h"
#include "storage/buffer_pool.h"
#include <sstream>
#include <filesystem>
#include <algorithm>
#include <cctype>

namespace misql {

// 定义系统表名称
const std::string Catalog::TABLES_TABLE_NAME = "sys_tables";
const std::string Catalog::COLUMNS_TABLE_NAME = "sys_columns";

Catalog::Catalog() : storage_engine_(nullptr), use_persistence_(false) {}

Catalog::Catalog(StorageEngine* storage_engine, bool use_persistence)
    : storage_engine_(storage_engine), use_persistence_(use_persistence) {
    if (use_persistence_) {
        // 创建data目录中的系统元数据存储
        std::filesystem::create_directories("data");

        // 初始化系统元数据专用存储组件
        metadata_page_manager_ = std::make_unique<PageManager>("data/sys_metadata.db");
        metadata_buffer_pool_ = std::make_unique<BufferPool>(16, metadata_page_manager_.get());
        metadata_storage_engine_ = std::make_unique<StorageEngine>(metadata_buffer_pool_.get());

        InitializeSystemTables();
        LoadMetadataFromStorage();
    }
}

bool Catalog::CreateTable(const std::string& table_name, const std::vector<ColumnDef>& columns) {
    // 将表名转换为大写以保持一致性（SQL标准）
    std::string upper_table_name = table_name;
    std::transform(upper_table_name.begin(), upper_table_name.end(), upper_table_name.begin(), ::toupper);

    // 检查表是否已经存在
    if (HasTable(upper_table_name)) {
        return false;
    }

    // 创建表信息
    auto table_info = std::make_unique<TableInfo>(upper_table_name, columns);

    // 保存元数据到持久化存储
    if (use_persistence_) {
        SaveTableMetadata(*table_info);
    }

    tables_[upper_table_name] = std::move(table_info);

    return true;
}

bool Catalog::CreateTable(std::unique_ptr<TableInfo> table_info) {
    if (!table_info) return false;

    const std::string& table_name = table_info->GetTableName();

    // 检查表是否已经存在（HasTable内部已经处理大小写转换）
    if (HasTable(table_name)) {
        return false;
    }

    // 将表名转换为大写存储
    std::string upper_table_name = table_name;
    std::transform(upper_table_name.begin(), upper_table_name.end(), upper_table_name.begin(), ::toupper);

    // 保存元数据到持久化存储
    if (use_persistence_) {
        SaveTableMetadata(*table_info);
    }

    tables_[upper_table_name] = std::move(table_info);
    return true;
}

bool Catalog::DropTable(const std::string& table_name) {
    // 将表名转换为大写以保持一致性（SQL标准）
    std::string upper_table_name = table_name;
    std::transform(upper_table_name.begin(), upper_table_name.end(), upper_table_name.begin(), ::toupper);

    auto it = tables_.find(upper_table_name);
    if (it != tables_.end()) {
        // 删除持久化元数据
        if (use_persistence_) {
            DeleteTableMetadata(upper_table_name);
        }

        tables_.erase(it);
        return true;
    }
    return false;
}

const TableInfo* Catalog::GetTable(const std::string& table_name) const {
    // 将表名转换为大写以保持一致性（SQL标准）
    std::string upper_table_name = table_name;
    std::transform(upper_table_name.begin(), upper_table_name.end(), upper_table_name.begin(), ::toupper);

    auto it = tables_.find(upper_table_name);
    if (it != tables_.end()) {
        return it->second.get();
    }
    return nullptr;
}

bool Catalog::HasTable(const std::string& table_name) const {
    // 将表名转换为大写以保持一致性（SQL标准）
    std::string upper_table_name = table_name;
    std::transform(upper_table_name.begin(), upper_table_name.end(), upper_table_name.begin(), ::toupper);
    return tables_.find(upper_table_name) != tables_.end();
}

bool Catalog::TableExists(const std::string& table_name) const {
    return HasTable(table_name);
}

std::vector<std::string> Catalog::GetTableNames() const {
    std::vector<std::string> names;
    for (const auto& pair : tables_) {
        names.push_back(pair.first);
    }
    return names;
}

void Catalog::Clear() {
    tables_.clear();
}

std::string Catalog::ToString() const {
    std::ostringstream oss;
    oss << "Catalog (" << tables_.size() << " tables):\n";

    for (const auto& pair : tables_) {
        oss << "  " << pair.second->ToString() << "\n";
    }

    return oss.str();
}

void Catalog::InitializeSystemTables() {
    if (!metadata_storage_engine_) return;

    // 创建系统表的表结构
    // sys_tables表：存储表信息
    std::vector<ColumnDef> tables_columns = {
        {"table_name", DataType::VARCHAR, 255},
        {"table_id", DataType::INTEGER, 0}
    };

    // sys_columns表：存储列信息
    std::vector<ColumnDef> columns_columns = {
        {"table_name", DataType::VARCHAR, 255},
        {"column_name", DataType::VARCHAR, 255},
        {"column_type", DataType::INTEGER, 0},
        {"column_length", DataType::INTEGER, 0},
        {"column_index", DataType::INTEGER, 0}
    };

    // 如果系统表不存在，则创建（在元数据存储中）
    if (!HasTable(TABLES_TABLE_NAME)) {
        auto tables_info = std::make_unique<TableInfo>(TABLES_TABLE_NAME, tables_columns);
        tables_[TABLES_TABLE_NAME] = std::move(tables_info);
        metadata_storage_engine_->CreateTableStorage(TABLES_TABLE_NAME);
    }

    if (!HasTable(COLUMNS_TABLE_NAME)) {
        auto columns_info = std::make_unique<TableInfo>(COLUMNS_TABLE_NAME, columns_columns);
        tables_[COLUMNS_TABLE_NAME] = std::move(columns_info);
        metadata_storage_engine_->CreateTableStorage(COLUMNS_TABLE_NAME);
    }
}

bool Catalog::LoadMetadataFromStorage() {
    if (!metadata_storage_engine_ || !use_persistence_) return false;

    try {
        // 从sys_tables表中加载所有表信息
        auto table_records = metadata_storage_engine_->ScanTable(TABLES_TABLE_NAME);

        for (const auto& table_record : table_records) {
            if (table_record.values.size() >= 2) {
                std::string table_name = table_record.values[0].str_val;

                // 跳过系统表本身（避免重复加载）
                if (table_name == TABLES_TABLE_NAME || table_name == COLUMNS_TABLE_NAME) {
                    continue;
                }

                // 从sys_columns表中加载该表的列信息
                auto column_records = metadata_storage_engine_->ScanTable(COLUMNS_TABLE_NAME);
                std::vector<ColumnDef> columns;

                for (const auto& column_record : column_records) {
                    if (column_record.values.size() >= 5 &&
                        column_record.values[0].str_val == table_name) {

                        ColumnDef column(
                            column_record.values[1].str_val,
                            static_cast<DataType>(column_record.values[2].int_val),
                            static_cast<size_t>(column_record.values[3].int_val)
                        );

                        columns.push_back(column);
                    }
                }

                // 根据column_index排序
                std::sort(columns.begin(), columns.end(),
                    [&column_records, &table_name](const ColumnDef& a, const ColumnDef& b) {
                        // 找到对应的索引
                        int index_a = -1, index_b = -1;
                        for (const auto& record : column_records) {
                            if (record.values.size() >= 5 &&
                                record.values[0].str_val == table_name) {
                                if (record.values[1].str_val == a.name) {
                                    index_a = record.values[4].int_val;
                                }
                                if (record.values[1].str_val == b.name) {
                                    index_b = record.values[4].int_val;
                                }
                            }
                        }
                        return index_a < index_b;
                    });

                // 重建表信息
                if (!columns.empty()) {
                    // 确保表名是大写的
                    std::string upper_table_name = table_name;
                    std::transform(upper_table_name.begin(), upper_table_name.end(), upper_table_name.begin(), ::toupper);

                    auto table_info = std::make_unique<TableInfo>(upper_table_name, columns);
                    tables_[upper_table_name] = std::move(table_info);

                    // 确保存储引擎中也有对应的表存储
                    if (storage_engine_) {
                        storage_engine_->CreateTableStorage(upper_table_name);
                    }
                }
            }
        }

        return true;
    } catch (...) {
        // 如果加载失败，返回false但不影响系统运行
        return false;
    }
}

bool Catalog::SaveTableMetadata(const TableInfo& table_info) {
    if (!metadata_storage_engine_ || !use_persistence_) return true;

    // 简化实现：将表元数据保存到系统表
    // 在完整实现中，这里会插入记录到sys_tables和sys_columns表

    // 创建表记录
    Record table_record;
    table_record.values.push_back(Value(table_info.GetTableName()));
    table_record.values.push_back(Value(static_cast<int32_t>(tables_.size())));

    metadata_storage_engine_->InsertRecord(TABLES_TABLE_NAME, table_record);

    // 创建列记录
    const auto& columns = table_info.GetColumns();
    for (size_t i = 0; i < columns.size(); ++i) {
        Record column_record;
        column_record.values.push_back(Value(table_info.GetTableName()));
        column_record.values.push_back(Value(columns[i].name));
        column_record.values.push_back(Value(static_cast<int32_t>(columns[i].type)));
        column_record.values.push_back(Value(static_cast<int32_t>(columns[i].max_length)));
        column_record.values.push_back(Value(static_cast<int32_t>(i)));

        metadata_storage_engine_->InsertRecord(COLUMNS_TABLE_NAME, column_record);
    }

    return true;
}

bool Catalog::DeleteTableMetadata(const std::string& table_name) {
    if (!metadata_storage_engine_ || !use_persistence_) return true;

    // 简化实现：从系统表中删除表元数据
    // 在完整实现中，这里会删除sys_tables和sys_columns表中的相关记录

    return true;
}

} // namespace misql