#include "catalog/table_info.h"
#include <sstream>

namespace misql {

TableInfo::TableInfo(const std::string& name, const std::vector<ColumnDef>& columns)
    : table_name_(name), columns_(columns) {
    
    // 构建列名到索引的映射
    for (size_t i = 0; i < columns_.size(); ++i) {
        column_name_to_index_[columns_[i].name] = i;
    }
}

bool TableInfo::GetColumnIndex(const std::string& column_name, size_t& index) const {
    auto it = column_name_to_index_.find(column_name);
    if (it != column_name_to_index_.end()) {
        index = it->second;
        return true;
    }
    return false;
}

const ColumnDef* TableInfo::GetColumn(const std::string& column_name) const {
    size_t index;
    if (GetColumnIndex(column_name, index)) {
        return &columns_[index];
    }
    return nullptr;
}

const ColumnDef& TableInfo::GetColumn(size_t index) const {
    return columns_[index];
}

bool TableInfo::HasColumn(const std::string& column_name) const {
    return column_name_to_index_.find(column_name) != column_name_to_index_.end();
}

std::string TableInfo::ToString() const {
    std::ostringstream oss;
    oss << "Table: " << table_name_ << " (";
    
    for (size_t i = 0; i < columns_.size(); ++i) {
        if (i > 0) oss << ", ";
        oss << columns_[i].name;
        
        switch (columns_[i].type) {
            case DataType::INTEGER:
                oss << ":INTEGER";
                break;
            case DataType::VARCHAR:
                oss << ":VARCHAR(" << columns_[i].max_length << ")";
                break;
            case DataType::BOOLEAN:
                oss << ":BOOLEAN";
                break;
            default:
                oss << ":UNKNOWN";
                break;
        }
    }
    
    oss << ")";
    return oss.str();
}

} // namespace misql