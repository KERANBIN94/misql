#include "execution/execution_engine.h"
#include "sql/ast.h"
#include <iostream>
#include <sstream>

namespace misql {

// PhysicalCreateTable实现
PhysicalCreateTable::PhysicalCreateTable(const std::string& table_name,
                                       const std::vector<ColumnDef>& columns,
                                       Catalog* catalog, StorageEngine* storage_engine)
    : table_name_(table_name), columns_(columns), catalog_(catalog), storage_engine_(storage_engine) {}

ExecutionResult PhysicalCreateTable::Execute() {
    // 检查表是否已存在
    if (catalog_->TableExists(table_name_)) {
        return ExecutionResult(false, "Table '" + table_name_ + "' already exists");
    }

    // 创建表信息
    auto table_info = std::make_unique<TableInfo>(table_name_, columns_);

    // 添加到catalog
    if (!catalog_->CreateTable(std::move(table_info))) {
        return ExecutionResult(false, "Failed to create table in catalog");
    }

    // 创建存储空间
    if (!storage_engine_->CreateTableStorage(table_name_)) {
        catalog_->DropTable(table_name_);  // 回滚
        return ExecutionResult(false, "Failed to create storage for table");
    }

    return ExecutionResult(true, "Table '" + table_name_ + "' created successfully");
}

std::string PhysicalCreateTable::ToString() const {
    return "PhysicalCreateTable: " + table_name_;
}

// PhysicalInsert实现
PhysicalInsert::PhysicalInsert(const std::string& table_name,
                             const std::vector<std::string>& columns,
                             const std::vector<std::vector<Value>>& values,
                             Catalog* catalog, StorageEngine* storage_engine)
    : table_name_(table_name), columns_(columns), values_(values),
      catalog_(catalog), storage_engine_(storage_engine) {}

ExecutionResult PhysicalInsert::Execute() {
    // 检查表是否存在
    if (!catalog_->TableExists(table_name_)) {
        return ExecutionResult(false, "Table '" + table_name_ + "' does not exist");
    }

    auto table_info = catalog_->GetTable(table_name_);
    if (!table_info) {
        return ExecutionResult(false, "Failed to get table info");
    }

    // 插入每一行
    int inserted_count = 0;
    for (const auto& value_row : values_) {
        Record record(value_row);
        if (storage_engine_->InsertRecord(table_name_, record)) {
            inserted_count++;
        } else {
            return ExecutionResult(false, "Failed to insert record");
        }
    }

    return ExecutionResult(true, "Inserted " + std::to_string(inserted_count) + " record(s)");
}

std::string PhysicalInsert::ToString() const {
    return "PhysicalInsert: " + table_name_;
}

// PhysicalSeqScan实现
PhysicalSeqScan::PhysicalSeqScan(const std::string& table_name,
                                Catalog* catalog, StorageEngine* storage_engine)
    : table_name_(table_name), catalog_(catalog), storage_engine_(storage_engine) {}

ExecutionResult PhysicalSeqScan::Execute() {
    // 检查表是否存在
    if (!catalog_->TableExists(table_name_)) {
        return ExecutionResult(false, "Table '" + table_name_ + "' does not exist");
    }

    ExecutionResult result(true, "Scan completed");
    result.records = storage_engine_->ScanTable(table_name_);

    return result;
}

std::string PhysicalSeqScan::ToString() const {
    return "PhysicalSeqScan: " + table_name_;
}

// PhysicalFilter实现
PhysicalFilter::PhysicalFilter(std::unique_ptr<PhysicalOperator> child,
                              std::unique_ptr<Expression> predicate,
                              Catalog* catalog, const std::string& table_name)
    : child_(std::move(child)), predicate_(std::move(predicate)),
      catalog_(catalog), table_name_(table_name) {}

ExecutionResult PhysicalFilter::Execute() {
    auto child_result = child_->Execute();
    if (!child_result.success) {
        return child_result;
    }

    ExecutionResult result(true, "Filter completed");
    for (const auto& record : child_result.records) {
        if (EvaluatePredicate(record)) {
            result.records.push_back(record);
        }
    }

    return result;
}

std::string PhysicalFilter::ToString() const {
    return "PhysicalFilter";
}

bool PhysicalFilter::EvaluatePredicate(const Record& record) {
    if (!predicate_) return true;

    Value result = EvaluateExpression(predicate_.get(), record);

    // 如果结果是布尔类型，直接返回
    if (result.type == DataType::BOOLEAN) {
        return result.bool_val;
    }

    // 其他情况返回false
    return false;
}

Value PhysicalFilter::EvaluateExpression(const Expression* expr, const Record& record) {
    if (auto literal_expr = dynamic_cast<const LiteralExpression*>(expr)) {
        return literal_expr->value;
    } else if (auto column_expr = dynamic_cast<const ColumnExpression*>(expr)) {
        // 获取表信息
        const TableInfo* table_info = catalog_->GetTable(table_name_);
        if (!table_info) {
            return Value(false); // 错误情况
        }

        // 找到列索引
        size_t column_index;
        if (table_info->GetColumnIndex(column_expr->column_name, column_index)) {
            if (column_index < record.values.size()) {
                return record.values[column_index];
            }
        }

        // 如果找不到列，返回false
        return Value(false);
    } else if (auto binary_expr = dynamic_cast<const BinaryExpression*>(expr)) {
        // 递归评估二元表达式
        Value left_val = EvaluateExpression(binary_expr->left.get(), record);
        Value right_val = EvaluateExpression(binary_expr->right.get(), record);

        // 处理各种比较操作
        switch (binary_expr->op) {
            case BinaryExpression::OpType::EQUAL:
                return Value(left_val == right_val);
            case BinaryExpression::OpType::NOT_EQUAL:
                return Value(!(left_val == right_val));
            case BinaryExpression::OpType::AND:
                if (left_val.type == DataType::BOOLEAN && right_val.type == DataType::BOOLEAN) {
                    return Value(left_val.bool_val && right_val.bool_val);
                }
                return Value(false);
            case BinaryExpression::OpType::OR:
                if (left_val.type == DataType::BOOLEAN && right_val.type == DataType::BOOLEAN) {
                    return Value(left_val.bool_val || right_val.bool_val);
                }
                return Value(false);
            default:
                return Value(false);
        }
    }

    // 未知表达式类型
    return Value(false);
}

// PhysicalProject实现
PhysicalProject::PhysicalProject(std::unique_ptr<PhysicalOperator> child,
                                std::vector<std::unique_ptr<Expression>> expressions,
                                Catalog* catalog, const std::string& table_name)
    : child_(std::move(child)), expressions_(std::move(expressions)),
      catalog_(catalog), table_name_(table_name) {}

ExecutionResult PhysicalProject::Execute() {
    auto child_result = child_->Execute();
    if (!child_result.success) {
        return child_result;
    }

    ExecutionResult result(true, "Project completed");
    for (const auto& record : child_result.records) {
        result.records.push_back(ProjectRecord(record));
    }

    return result;
}

std::string PhysicalProject::ToString() const {
    return "PhysicalProject";
}

Record PhysicalProject::ProjectRecord(const Record& record) {
    Record projected_record;

    // 根据投影表达式评估每一列
    for (const auto& expr : expressions_) {
        Value projected_value = EvaluateExpression(expr.get(), record);
        projected_record.values.push_back(projected_value);
    }

    return projected_record;
}

Value PhysicalProject::EvaluateExpression(const Expression* expr, const Record& record) {
    if (auto literal_expr = dynamic_cast<const LiteralExpression*>(expr)) {
        return literal_expr->value;
    } else if (auto column_expr = dynamic_cast<const ColumnExpression*>(expr)) {
        // 获取表信息
        const TableInfo* table_info = catalog_->GetTable(table_name_);
        if (!table_info) {
            return Value(0); // 错误情况，返回默认值
        }

        // 找到列索引
        size_t column_index;
        if (table_info->GetColumnIndex(column_expr->column_name, column_index)) {
            if (column_index < record.values.size()) {
                return record.values[column_index];
            }
        }

        // 如果找不到列，返回NULL值（用INTEGER类型的0表示）
        return Value(0);
    } else if (auto binary_expr = dynamic_cast<const BinaryExpression*>(expr)) {
        // 递归评估二元表达式
        Value left_val = EvaluateExpression(binary_expr->left.get(), record);
        Value right_val = EvaluateExpression(binary_expr->right.get(), record);

        // 简化实现：只处理简单的比较操作
        // TODO: 实现完整的二元操作评估
        switch (binary_expr->op) {
            case BinaryExpression::OpType::EQUAL:
                return Value(left_val == right_val);
            default:
                return Value(false);
        }
    }

    // 未知表达式类型，返回默认值
    return Value(0);
}

// PhysicalDelete实现
PhysicalDelete::PhysicalDelete(const std::string& table_name,
                              std::unique_ptr<Expression> where_clause,
                              Catalog* catalog, StorageEngine* storage_engine)
    : table_name_(table_name), where_clause_(std::move(where_clause)),
      catalog_(catalog), storage_engine_(storage_engine) {}

ExecutionResult PhysicalDelete::Execute() {
    // 检查表是否存在
    if (!catalog_->TableExists(table_name_)) {
        return ExecutionResult(false, "Table '" + table_name_ + "' does not exist");
    }

    // 简化实现：删除所有记录
    if (storage_engine_->DeleteRecords(table_name_)) {
        return ExecutionResult(true, "Records deleted from " + table_name_);
    }

    return ExecutionResult(false, "Failed to delete records");
}

std::string PhysicalDelete::ToString() const {
    return "PhysicalDelete: " + table_name_;
}

// ExecutionEngine实现
ExecutionEngine::ExecutionEngine(Catalog* catalog, StorageEngine* storage_engine)
    : catalog_(catalog), storage_engine_(storage_engine) {}

ExecutionResult ExecutionEngine::Execute(const LogicalOperator* logical_plan) {
    if (!logical_plan) {
        return ExecutionResult(false, "No execution plan provided");
    }

    auto physical_plan = ConvertToPhysical(logical_plan);
    if (!physical_plan) {
        return ExecutionResult(false, "Failed to convert logical plan to physical plan");
    }

    return physical_plan->Execute();
}

std::unique_ptr<PhysicalOperator> ExecutionEngine::ConvertToPhysical(const LogicalOperator* logical_op) {
    if (auto create_table = dynamic_cast<const LogicalCreateTable*>(logical_op)) {
        return ConvertCreateTable(create_table);
    } else if (auto insert = dynamic_cast<const LogicalInsert*>(logical_op)) {
        return ConvertInsert(insert);
    } else if (auto seq_scan = dynamic_cast<const LogicalSeqScan*>(logical_op)) {
        return ConvertSeqScan(seq_scan);
    } else if (auto filter = dynamic_cast<const LogicalFilter*>(logical_op)) {
        return ConvertFilter(filter);
    } else if (auto project = dynamic_cast<const LogicalProject*>(logical_op)) {
        return ConvertProject(project);
    } else if (auto delete_op = dynamic_cast<const LogicalDelete*>(logical_op)) {
        return ConvertDelete(delete_op);
    }
    return nullptr;
}

std::unique_ptr<PhysicalOperator> ExecutionEngine::ConvertCreateTable(const LogicalCreateTable* logical_op) {
    return std::make_unique<PhysicalCreateTable>(
        logical_op->table_name, logical_op->columns, catalog_, storage_engine_);
}

std::unique_ptr<PhysicalOperator> ExecutionEngine::ConvertInsert(const LogicalInsert* logical_op) {
    return std::make_unique<PhysicalInsert>(
        logical_op->table_name, logical_op->columns, logical_op->values,
        catalog_, storage_engine_);
}

std::unique_ptr<PhysicalOperator> ExecutionEngine::ConvertSeqScan(const LogicalSeqScan* logical_op) {
    return std::make_unique<PhysicalSeqScan>(
        logical_op->table_name, catalog_, storage_engine_);
}

std::unique_ptr<PhysicalOperator> ExecutionEngine::ConvertFilter(const LogicalFilter* logical_op) {
    auto child = ConvertToPhysical(logical_op->child.get());
    if (!child) return nullptr;

    auto predicate = CloneExpression(logical_op->predicate.get());

    // 从逻辑计划中提取表名
    std::string table_name = ExtractTableName(logical_op->child.get());

    return std::make_unique<PhysicalFilter>(std::move(child), std::move(predicate),
                                           catalog_, table_name);
}

std::unique_ptr<PhysicalOperator> ExecutionEngine::ConvertProject(const LogicalProject* logical_op) {
    auto child = ConvertToPhysical(logical_op->child.get());
    if (!child) return nullptr;

    std::vector<std::unique_ptr<Expression>> expressions;
    for (const auto& expr : logical_op->expressions) {
        expressions.push_back(CloneExpression(expr.get()));
    }

    // 从逻辑计划中提取表名
    std::string table_name = ExtractTableName(logical_op->child.get());

    return std::make_unique<PhysicalProject>(std::move(child), std::move(expressions),
                                            catalog_, table_name);
}

std::unique_ptr<PhysicalOperator> ExecutionEngine::ConvertDelete(const LogicalDelete* logical_op) {
    auto where_clause = CloneExpression(logical_op->where_clause.get());
    return std::make_unique<PhysicalDelete>(
        logical_op->table_name, std::move(where_clause), catalog_, storage_engine_);
}

std::unique_ptr<Expression> ExecutionEngine::CloneExpression(const Expression* expr) {
    if (!expr) return nullptr;

    // 根据表达式类型进行深拷贝
    if (auto literal = dynamic_cast<const LiteralExpression*>(expr)) {
        return std::make_unique<LiteralExpression>(literal->value);
    } else if (auto column = dynamic_cast<const ColumnExpression*>(expr)) {
        return std::make_unique<ColumnExpression>(column->table_name, column->column_name);
    } else if (auto binary = dynamic_cast<const BinaryExpression*>(expr)) {
        auto left_clone = CloneExpression(binary->left.get());
        auto right_clone = CloneExpression(binary->right.get());
        return std::make_unique<BinaryExpression>(std::move(left_clone), binary->op, std::move(right_clone));
    }

    return nullptr;
}

std::string ExecutionEngine::ExtractTableName(const LogicalOperator* logical_op) {
    if (auto seq_scan = dynamic_cast<const LogicalSeqScan*>(logical_op)) {
        return seq_scan->table_name;
    } else if (auto filter = dynamic_cast<const LogicalFilter*>(logical_op)) {
        return ExtractTableName(filter->child.get());
    } else if (auto project = dynamic_cast<const LogicalProject*>(logical_op)) {
        return ExtractTableName(project->child.get());
    }

    // 如果找不到表名，返回空字符串
    return "";
}

} // namespace misql