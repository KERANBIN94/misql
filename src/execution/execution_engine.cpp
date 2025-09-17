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
                              std::unique_ptr<Expression> predicate)
    : child_(std::move(child)), predicate_(std::move(predicate)) {}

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
    // 简化实现：始终返回true
    // 在完整实现中，这里会评估谓词表达式
    return true;
}

// PhysicalProject实现
PhysicalProject::PhysicalProject(std::unique_ptr<PhysicalOperator> child,
                                std::vector<std::unique_ptr<Expression>> expressions)
    : child_(std::move(child)), expressions_(std::move(expressions)) {}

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
    // 简化实现：返回原记录
    // 在完整实现中，这里会根据投影表达式生成新记录
    return record;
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
    return std::make_unique<PhysicalFilter>(std::move(child), std::move(predicate));
}

std::unique_ptr<PhysicalOperator> ExecutionEngine::ConvertProject(const LogicalProject* logical_op) {
    auto child = ConvertToPhysical(logical_op->child.get());
    if (!child) return nullptr;

    std::vector<std::unique_ptr<Expression>> expressions;
    for (const auto& expr : logical_op->expressions) {
        expressions.push_back(CloneExpression(expr.get()));
    }

    return std::make_unique<PhysicalProject>(std::move(child), std::move(expressions));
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

} // namespace misql