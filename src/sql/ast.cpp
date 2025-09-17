#include "sql/ast.h"
#include <sstream>

namespace misql {

std::string LiteralExpression::ToString() const {
    return value.ToString();
}

std::string ColumnExpression::ToString() const {
    if (!table_name.empty()) {
        return table_name + "." + column_name;
    }
    return column_name;
}

std::string BinaryExpression::ToString() const {
    return "(" + left->ToString() + " " + OpTypeToString(op) + " " + right->ToString() + ")";
}

std::string BinaryExpression::OpTypeToString(OpType op) {
    switch (op) {
        case OpType::EQUAL: return "=";
        case OpType::NOT_EQUAL: return "!=";
        case OpType::LESS_THAN: return "<";
        case OpType::GREATER_THAN: return ">";
        case OpType::LESS_EQUAL: return "<=";
        case OpType::GREATER_EQUAL: return ">=";
        case OpType::PLUS: return "+";
        case OpType::MINUS: return "-";
        case OpType::MULTIPLY: return "*";
        case OpType::DIVIDE: return "/";
        case OpType::AND: return "AND";
        case OpType::OR: return "OR";
        default: return "UNKNOWN";
    }
}

std::string CreateTableStatement::ToString() const {
    std::ostringstream oss;
    oss << "CREATE TABLE " << table_name << " (";
    
    for (size_t i = 0; i < columns.size(); ++i) {
        if (i > 0) oss << ", ";
        oss << columns[i].name << " ";
        
        switch (columns[i].type) {
            case DataType::INTEGER:
                oss << "INTEGER";
                break;
            case DataType::VARCHAR:
                oss << "VARCHAR(" << columns[i].max_length << ")";
                break;
            case DataType::BOOLEAN:
                oss << "BOOLEAN";
                break;
            default:
                oss << "UNKNOWN";
                break;
        }
    }
    
    oss << ")";
    return oss.str();
}

std::string InsertStatement::ToString() const {
    std::ostringstream oss;
    oss << "INSERT INTO " << table_name;
    
    if (!columns.empty()) {
        oss << " (";
        for (size_t i = 0; i < columns.size(); ++i) {
            if (i > 0) oss << ", ";
            oss << columns[i];
        }
        oss << ")";
    }
    
    oss << " VALUES ";
    
    for (size_t i = 0; i < values.size(); ++i) {
        if (i > 0) oss << ", ";
        oss << "(";
        
        for (size_t j = 0; j < values[i].size(); ++j) {
            if (j > 0) oss << ", ";
            oss << values[i][j]->ToString();
        }
        
        oss << ")";
    }
    
    return oss.str();
}

std::string SelectStatement::ToString() const {
    std::ostringstream oss;
    oss << "SELECT ";
    
    for (size_t i = 0; i < select_list.size(); ++i) {
        if (i > 0) oss << ", ";
        oss << select_list[i]->ToString();
    }
    
    if (!from_tables.empty()) {
        oss << " FROM ";
        for (size_t i = 0; i < from_tables.size(); ++i) {
            if (i > 0) oss << ", ";
            oss << from_tables[i];
        }
    }
    
    if (where_clause) {
        oss << " WHERE " << where_clause->ToString();
    }
    
    return oss.str();
}

std::string DeleteStatement::ToString() const {
    std::ostringstream oss;
    oss << "DELETE FROM " << table_name;
    
    if (where_clause) {
        oss << " WHERE " << where_clause->ToString();
    }
    
    return oss.str();
}

} // namespace misql