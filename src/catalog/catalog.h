#pragma once

#include "catalog/table_info.h"
#include "common/types.h"
#include <unordered_map>
#include <memory>

namespace misql {

// 前向声明
class StorageEngine;

// 前向声明
class PageManager;
class BufferPool;

// 系统目录管理器
class Catalog {
private:
    std::unordered_map<std::string, std::unique_ptr<TableInfo>> tables_;
    StorageEngine* storage_engine_;  // 用于持久化元数据
    bool use_persistence_;            // 是否启用持久化

    // 系统元数据专用存储组件
    std::unique_ptr<PageManager> metadata_page_manager_;
    std::unique_ptr<BufferPool> metadata_buffer_pool_;
    std::unique_ptr<StorageEngine> metadata_storage_engine_;

    // 系统表名称
    static const std::string TABLES_TABLE_NAME;
    static const std::string COLUMNS_TABLE_NAME;

    // 持久化相关方法
    bool LoadMetadataFromStorage();
    bool SaveTableMetadata(const TableInfo& table_info);
    bool DeleteTableMetadata(const std::string& table_name);
    void InitializeSystemTables();
    
public:
    // 构造函数
    Catalog();
    explicit Catalog(StorageEngine* storage_engine, bool use_persistence = false);
    ~Catalog() = default;
    
    // 创建表
    bool CreateTable(const std::string& table_name, const std::vector<ColumnDef>& columns);
    bool CreateTable(std::unique_ptr<TableInfo> table_info);

    // 删除表
    bool DropTable(const std::string& table_name);

    // 获取表信息
    const TableInfo* GetTable(const std::string& table_name) const;

    // 检查表是否存在
    bool HasTable(const std::string& table_name) const;
    bool TableExists(const std::string& table_name) const;
    
    // 获取所有表名
    std::vector<std::string> GetTableNames() const;
    
    // 清空目录（主要用于测试）
    void Clear();
    
    std::string ToString() const;
};

} // namespace misql