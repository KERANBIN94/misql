#pragma once

#include "common/types.h"
#include <vector>
#include <string>
#include <unordered_map>

namespace misql {

// 表信息
class TableInfo {
private:
    std::string table_name_;
    std::vector<ColumnDef> columns_;
    std::unordered_map<std::string, size_t> column_name_to_index_;
    
public:
    TableInfo(const std::string& name, const std::vector<ColumnDef>& columns);
    
    const std::string& GetTableName() const { return table_name_; }
    const std::vector<ColumnDef>& GetColumns() const { return columns_; }
    size_t GetColumnCount() const { return columns_.size(); }
    
    // 根据列名获取列索引
    bool GetColumnIndex(const std::string& column_name, size_t& index) const;
    
    // 根据列名获取列定义
    const ColumnDef* GetColumn(const std::string& column_name) const;
    
    // 根据索引获取列定义
    const ColumnDef& GetColumn(size_t index) const;
    
    // 检查列是否存在
    bool HasColumn(const std::string& column_name) const;
    
    std::string ToString() const;
};

} // namespace misql