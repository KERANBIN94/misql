#include "sql/semantic_analyzer.h"
#include <iostream>

namespace misql {

SemanticAnalyzer::SemanticAnalyzer(Catalog* catalog) : catalog_(catalog) {}

void SemanticAnalyzer::AddError(ErrorType type, const std::string& message) {
    errors_.emplace_back(type, 0, 0, message);
}

bool SemanticAnalyzer::Analyze(const std::vector<std::unique_ptr<Statement>>& statements) {
    bool success = true;
    
    for (const auto& stmt : statements) {
        bool stmt_success = false;
        
        if (auto create_stmt = dynamic_cast<const CreateTableStatement*>(stmt.get())) {
            stmt_success = AnalyzeCreateTableStatement(create_stmt);
        } else if (auto insert_stmt = dynamic_cast<const InsertStatement*>(stmt.get())) {
            stmt_success = AnalyzeInsertStatement(insert_stmt);
        } else if (auto select_stmt = dynamic_cast<const SelectStatement*>(stmt.get())) {
            stmt_success = AnalyzeSelectStatement(select_stmt);
        } else if (auto delete_stmt = dynamic_cast<const DeleteStatement*>(stmt.get())) {
            stmt_success = AnalyzeDeleteStatement(delete_stmt);
        } else {
            AddError(ErrorType::SEMANTIC_ERROR, "Unknown statement type");
            stmt_success = false;
        }
        
        if (!stmt_success) {
            success = false;
        }
    }
    
    return success;
}

bool SemanticAnalyzer::AnalyzeCreateTableStatement(const CreateTableStatement* stmt) {
    // 检查表是否已经存在
    if (catalog_->HasTable(stmt->table_name)) {
        AddError(ErrorType::SEMANTIC_ERROR, "Table '" + stmt->table_name + "' already exists");
        return false;
    }
    
    // 检查列定义是否有重复名称
    std::unordered_map<std::string, bool> column_names;
    for (const auto& column : stmt->columns) {
        if (column_names.find(column.name) != column_names.end()) {
            AddError(ErrorType::SEMANTIC_ERROR, "Duplicate column name '" + column.name + "'");
            return false;
        }
        column_names[column.name] = true;
        
        // 检查VARCHAR类型是否有有效长度
        if (column.type == DataType::VARCHAR && column.max_length == 0) {
            AddError(ErrorType::SEMANTIC_ERROR, "VARCHAR column '" + column.name + "' must have a valid length");
            return false;
        }
    }
    
    // 在目录中创建表
    if (!catalog_->CreateTable(stmt->table_name, stmt->columns)) {
        AddError(ErrorType::SEMANTIC_ERROR, "Failed to create table '" + stmt->table_name + "'");
        return false;
    }
    
    return true;
}

bool SemanticAnalyzer::AnalyzeInsertStatement(const InsertStatement* stmt) {
    // 检查表是否存在
    const TableInfo* table = catalog_->GetTable(stmt->table_name);
    if (!table) {
        AddError(ErrorType::SEMANTIC_ERROR, "Table '" + stmt->table_name + "' does not exist");
        return false;
    }
    
    // 如果指定了列名，检查列是否存在
    std::vector<const ColumnDef*> target_columns;
    if (!stmt->columns.empty()) {
        for (const std::string& column_name : stmt->columns) {
            const ColumnDef* column = table->GetColumn(column_name);
            if (!column) {
                AddError(ErrorType::SEMANTIC_ERROR, "Column '" + column_name + "' does not exist in table '" + stmt->table_name + "'");
                return false;
            }
            target_columns.push_back(column);
        }
    } else {
        // 如果没有指定列名，使用所有列
        for (size_t i = 0; i < table->GetColumnCount(); ++i) {
            target_columns.push_back(&table->GetColumn(i));
        }
    }
    
    // 检查每一行的值
    for (size_t row = 0; row < stmt->values.size(); ++row) {
        const auto& value_row = stmt->values[row];
        
        // 检查值的数量是否匹配列的数量
        if (value_row.size() != target_columns.size()) {
            AddError(ErrorType::SEMANTIC_ERROR, 
                    "Row " + std::to_string(row + 1) + " has " + std::to_string(value_row.size()) + 
                    " values but " + std::to_string(target_columns.size()) + " columns expected");
            return false;
        }
        
        // 检查每个值的类型是否匹配列的类型
        for (size_t col = 0; col < value_row.size(); ++col) {
            DataType value_type = AnalyzeExpression(value_row[col].get(), {stmt->table_name});
            DataType column_type = target_columns[col]->type;
            
            if (value_type != column_type && value_type != DataType::INVALID) {
                AddError(ErrorType::SEMANTIC_ERROR, 
                        "Type mismatch in row " + std::to_string(row + 1) + ", column " + 
                        target_columns[col]->name + ": expected " + std::to_string(static_cast<int>(column_type)) + 
                        " but got " + std::to_string(static_cast<int>(value_type)));
                return false;
            }
        }
    }
    
    return true;
}

bool SemanticAnalyzer::AnalyzeSelectStatement(const SelectStatement* stmt) {
    // 检查FROM子句中的表是否存在
    for (const std::string& table_name : stmt->from_tables) {
        if (!catalog_->HasTable(table_name)) {
            AddError(ErrorType::SEMANTIC_ERROR, "Table '" + table_name + "' does not exist");
            return false;
        }
    }
    
    // 检查SELECT列表中的表达式
    for (const auto& expr : stmt->select_list) {
        DataType type = AnalyzeExpression(expr.get(), stmt->from_tables);
        if (type == DataType::INVALID) {
            return false;
        }
    }
    
    // 检查WHERE子句
    if (stmt->where_clause) {
        DataType type = AnalyzeExpression(stmt->where_clause.get(), stmt->from_tables);
        if (type == DataType::INVALID) {
            return false;
        }
        
        // WHERE子句应该返回布尔类型
        if (type != DataType::BOOLEAN) {
            AddError(ErrorType::SEMANTIC_ERROR, "WHERE clause must return a boolean value");
            return false;
        }
    }
    
    return true;
}

bool SemanticAnalyzer::AnalyzeDeleteStatement(const DeleteStatement* stmt) {
    // 检查表是否存在
    if (!catalog_->HasTable(stmt->table_name)) {
        AddError(ErrorType::SEMANTIC_ERROR, "Table '" + stmt->table_name + "' does not exist");
        return false;
    }
    
    // 检查WHERE子句
    if (stmt->where_clause) {
        DataType type = AnalyzeExpression(stmt->where_clause.get(), {stmt->table_name});
        if (type == DataType::INVALID) {
            return false;
        }
        
        // WHERE子句应该返回布尔类型
        if (type != DataType::BOOLEAN) {
            AddError(ErrorType::SEMANTIC_ERROR, "WHERE clause must return a boolean value");
            return false;
        }
    }
    
    return true;
}

DataType SemanticAnalyzer::AnalyzeExpression(const Expression* expr, const std::vector<std::string>& table_names) {
    if (auto literal_expr = dynamic_cast<const LiteralExpression*>(expr)) {
        return AnalyzeLiteralExpression(literal_expr);
    } else if (auto column_expr = dynamic_cast<const ColumnExpression*>(expr)) {
        return AnalyzeColumnExpression(column_expr, table_names);
    } else if (auto binary_expr = dynamic_cast<const BinaryExpression*>(expr)) {
        return AnalyzeBinaryExpression(binary_expr, table_names);
    }
    
    AddError(ErrorType::SEMANTIC_ERROR, "Unknown expression type");
    return DataType::INVALID;
}

DataType SemanticAnalyzer::AnalyzeLiteralExpression(const LiteralExpression* expr) {
    return expr->value.type;
}

DataType SemanticAnalyzer::AnalyzeColumnExpression(const ColumnExpression* expr, const std::vector<std::string>& table_names) {
    const TableInfo* table = nullptr;
    
    if (!expr->table_name.empty()) {
        // 如果指定了表名，直接查找该表
        table = catalog_->GetTable(expr->table_name);
        if (!table) {
            AddError(ErrorType::SEMANTIC_ERROR, "Table '" + expr->table_name + "' does not exist");
            return DataType::INVALID;
        }
        
        // 检查表名是否在FROM子句中
        bool found = false;
        for (const std::string& table_name : table_names) {
            if (table_name == expr->table_name) {
                found = true;
                break;
            }
        }
        if (!found) {
            AddError(ErrorType::SEMANTIC_ERROR, "Table '" + expr->table_name + "' not in FROM clause");
            return DataType::INVALID;
        }
    } else {
        // 如果没有指定表名，在所有FROM表中查找列
        table = FindTableWithColumn(expr->column_name, table_names);
        if (!table) {
            AddError(ErrorType::SEMANTIC_ERROR, "Column '" + expr->column_name + "' not found in any table");
            return DataType::INVALID;
        }
    }
    
    const ColumnDef* column = table->GetColumn(expr->column_name);
    if (!column) {
        AddError(ErrorType::SEMANTIC_ERROR, "Column '" + expr->column_name + "' does not exist in table '" + table->GetTableName() + "'");
        return DataType::INVALID;
    }
    
    return column->type;
}

DataType SemanticAnalyzer::AnalyzeBinaryExpression(const BinaryExpression* expr, const std::vector<std::string>& table_names) {
    DataType left_type = AnalyzeExpression(expr->left.get(), table_names);
    DataType right_type = AnalyzeExpression(expr->right.get(), table_names);
    
    if (left_type == DataType::INVALID || right_type == DataType::INVALID) {
        return DataType::INVALID;
    }
    
    if (!CheckTypesCompatible(left_type, right_type, expr->op)) {
        AddError(ErrorType::SEMANTIC_ERROR, "Type mismatch in binary expression");
        return DataType::INVALID;
    }
    
    // 比较操作返回布尔类型
    switch (expr->op) {
        case BinaryExpression::OpType::EQUAL:
        case BinaryExpression::OpType::NOT_EQUAL:
        case BinaryExpression::OpType::LESS_THAN:
        case BinaryExpression::OpType::GREATER_THAN:
        case BinaryExpression::OpType::LESS_EQUAL:
        case BinaryExpression::OpType::GREATER_EQUAL:
            return DataType::BOOLEAN;
        case BinaryExpression::OpType::AND:
        case BinaryExpression::OpType::OR:
            return DataType::BOOLEAN;
        default:
            // 算术操作返回操作数的类型
            return left_type;
    }
}

bool SemanticAnalyzer::CheckTypesCompatible(DataType left, DataType right, BinaryExpression::OpType op) {
    // 对于大多数操作，两个操作数必须是相同类型
    if (left != right) {
        return false;
    }
    
    switch (op) {
        case BinaryExpression::OpType::EQUAL:
        case BinaryExpression::OpType::NOT_EQUAL:
            // 相等比较支持所有类型
            return true;
        case BinaryExpression::OpType::LESS_THAN:
        case BinaryExpression::OpType::GREATER_THAN:
        case BinaryExpression::OpType::LESS_EQUAL:
        case BinaryExpression::OpType::GREATER_EQUAL:
            // 比较操作只支持整数和字符串
            return left == DataType::INTEGER || left == DataType::VARCHAR;
        case BinaryExpression::OpType::PLUS:
        case BinaryExpression::OpType::MINUS:
        case BinaryExpression::OpType::MULTIPLY:
        case BinaryExpression::OpType::DIVIDE:
            // 算术操作只支持整数
            return left == DataType::INTEGER;
        case BinaryExpression::OpType::AND:
        case BinaryExpression::OpType::OR:
            // 逻辑操作只支持布尔类型
            return left == DataType::BOOLEAN;
        default:
            return false;
    }
}

const TableInfo* SemanticAnalyzer::FindTableWithColumn(const std::string& column_name, const std::vector<std::string>& table_names) {
    const TableInfo* found_table = nullptr;
    int count = 0;
    
    for (const std::string& table_name : table_names) {
        const TableInfo* table = catalog_->GetTable(table_name);
        if (table && table->HasColumn(column_name)) {
            found_table = table;
            count++;
        }
    }
    
    if (count > 1) {
        AddError(ErrorType::SEMANTIC_ERROR, "Column '" + column_name + "' is ambiguous");
        return nullptr;
    }
    
    return found_table;
}

} // namespace misql