#include "sql/execution_plan.h"
#include <sstream>
#include <iomanip>

namespace misql {

// LogicalCreateTable实现
std::string LogicalCreateTable::ToString() const {
    std::ostringstream oss;
    oss << "CreateTable(table=" << table_name << ", columns=[";
    for (size_t i = 0; i < columns.size(); ++i) {
        if (i > 0) oss << ", ";
        oss << columns[i].name << ":";
        switch (columns[i].type) {
            case DataType::INTEGER: oss << "INTEGER"; break;
            case DataType::VARCHAR: oss << "VARCHAR(" << columns[i].max_length << ")"; break;
            case DataType::BOOLEAN: oss << "BOOLEAN"; break;
            default: oss << "UNKNOWN"; break;
        }
    }
    oss << "])";
    return oss.str();
}

std::string LogicalCreateTable::ToJSON() const {
    std::ostringstream oss;
    oss << "{\n";
    oss << "  \"type\": \"CreateTable\",\n";
    oss << "  \"table_name\": \"" << table_name << "\",\n";
    oss << "  \"columns\": [\n";
    
    for (size_t i = 0; i < columns.size(); ++i) {
        if (i > 0) oss << ",\n";
        oss << "    {\n";
        oss << "      \"name\": \"" << columns[i].name << "\",\n";
        oss << "      \"type\": \"";
        switch (columns[i].type) {
            case DataType::INTEGER: oss << "INTEGER"; break;
            case DataType::VARCHAR: oss << "VARCHAR"; break;
            case DataType::BOOLEAN: oss << "BOOLEAN"; break;
            default: oss << "UNKNOWN"; break;
        }
        oss << "\"";
        if (columns[i].type == DataType::VARCHAR) {
            oss << ",\n      \"max_length\": " << columns[i].max_length;
        }
        oss << "\n    }";
    }
    
    oss << "\n  ]\n}";
    return oss.str();
}

// LogicalInsert实现
std::string LogicalInsert::ToString() const {
    std::ostringstream oss;
    oss << "Insert(table=" << table_name;
    
    if (!columns.empty()) {
        oss << ", columns=[";
        for (size_t i = 0; i < columns.size(); ++i) {
            if (i > 0) oss << ", ";
            oss << columns[i];
        }
        oss << "]";
    }
    
    oss << ", values=[";
    for (size_t i = 0; i < values.size(); ++i) {
        if (i > 0) oss << ", ";
        oss << "(";
        for (size_t j = 0; j < values[i].size(); ++j) {
            if (j > 0) oss << ", ";
            oss << values[i][j].ToString();
        }
        oss << ")";
    }
    oss << "])";
    
    return oss.str();
}

std::string LogicalInsert::ToJSON() const {
    std::ostringstream oss;
    oss << "{\n";
    oss << "  \"type\": \"Insert\",\n";
    oss << "  \"table_name\": \"" << table_name << "\",\n";
    
    if (!columns.empty()) {
        oss << "  \"columns\": [";
        for (size_t i = 0; i < columns.size(); ++i) {
            if (i > 0) oss << ", ";
            oss << "\"" << columns[i] << "\"";
        }
        oss << "],\n";
    }
    
    oss << "  \"values\": [\n";
    for (size_t i = 0; i < values.size(); ++i) {
        if (i > 0) oss << ",\n";
        oss << "    [";
        for (size_t j = 0; j < values[i].size(); ++j) {
            if (j > 0) oss << ", ";
            if (values[i][j].type == DataType::VARCHAR) {
                oss << "\"" << values[i][j].str_val << "\"";
            } else {
                oss << values[i][j].ToString();
            }
        }
        oss << "]";
    }
    oss << "\n  ]\n}";
    
    return oss.str();
}

// LogicalSeqScan实现
std::string LogicalSeqScan::ToString() const {
    return "SeqScan(table=" + table_name + ")";
}

std::string LogicalSeqScan::ToJSON() const {
    return "{\n  \"type\": \"SeqScan\",\n  \"table_name\": \"" + table_name + "\"\n}";
}

// LogicalFilter实现
std::string LogicalFilter::ToString() const {
    std::ostringstream oss;
    oss << "Filter(predicate=" << predicate->ToString() << ")\n";
    oss << "  " << child->ToString();
    return oss.str();
}

std::string LogicalFilter::ToJSON() const {
    std::ostringstream oss;
    oss << "{\n";
    oss << "  \"type\": \"Filter\",\n";
    oss << "  \"predicate\": \"" << predicate->ToString() << "\",\n";
    oss << "  \"child\": " << child->ToJSON() << "\n";
    oss << "}";
    return oss.str();
}

// LogicalProject实现
std::string LogicalProject::ToString() const {
    std::ostringstream oss;
    oss << "Project(expressions=[";
    for (size_t i = 0; i < expressions.size(); ++i) {
        if (i > 0) oss << ", ";
        oss << expressions[i]->ToString();
    }
    oss << "])\n";
    oss << "  " << child->ToString();
    return oss.str();
}

std::string LogicalProject::ToJSON() const {
    std::ostringstream oss;
    oss << "{\n";
    oss << "  \"type\": \"Project\",\n";
    oss << "  \"expressions\": [";
    for (size_t i = 0; i < expressions.size(); ++i) {
        if (i > 0) oss << ", ";
        oss << "\"" << expressions[i]->ToString() << "\"";
    }
    oss << "],\n";
    oss << "  \"child\": " << child->ToJSON() << "\n";
    oss << "}";
    return oss.str();
}

// LogicalDelete实现
std::string LogicalDelete::ToString() const {
    std::ostringstream oss;
    oss << "Delete(table=" << table_name;
    if (where_clause) {
        oss << ", where=" << where_clause->ToString();
    }
    oss << ")";
    return oss.str();
}

std::string LogicalDelete::ToJSON() const {
    std::ostringstream oss;
    oss << "{\n";
    oss << "  \"type\": \"Delete\",\n";
    oss << "  \"table_name\": \"" << table_name << "\"";
    if (where_clause) {
        oss << ",\n  \"where_clause\": \"" << where_clause->ToString() << "\"";
    }
    oss << "\n}";
    return oss.str();
}

// ExecutionPlanGenerator实现
std::unique_ptr<LogicalOperator> ExecutionPlanGenerator::GeneratePlan(const Statement* stmt) {
    if (auto create_stmt = dynamic_cast<const CreateTableStatement*>(stmt)) {
        return GenerateCreateTablePlan(create_stmt);
    } else if (auto insert_stmt = dynamic_cast<const InsertStatement*>(stmt)) {
        return GenerateInsertPlan(insert_stmt);
    } else if (auto select_stmt = dynamic_cast<const SelectStatement*>(stmt)) {
        return GenerateSelectPlan(select_stmt);
    } else if (auto delete_stmt = dynamic_cast<const DeleteStatement*>(stmt)) {
        return GenerateDeletePlan(delete_stmt);
    }
    
    return nullptr;
}

std::unique_ptr<LogicalOperator> ExecutionPlanGenerator::GenerateCreateTablePlan(const CreateTableStatement* stmt) {
    return std::make_unique<LogicalCreateTable>(stmt->table_name, stmt->columns);
}

std::unique_ptr<LogicalOperator> ExecutionPlanGenerator::GenerateInsertPlan(const InsertStatement* stmt) {
    // 转换表达式为值
    std::vector<std::vector<Value>> values;
    for (const auto& value_row : stmt->values) {
        std::vector<Value> row;
        for (const auto& expr : value_row) {
            row.push_back(EvaluateExpression(expr.get()));
        }
        values.push_back(row);
    }
    
    return std::make_unique<LogicalInsert>(stmt->table_name, stmt->columns, values);
}

std::unique_ptr<LogicalOperator> ExecutionPlanGenerator::GenerateSelectPlan(const SelectStatement* stmt) {
    std::unique_ptr<LogicalOperator> plan = nullptr;
    
    // 从FROM子句开始构建计划
    if (!stmt->from_tables.empty()) {
        // 目前只支持单表查询
        plan = std::make_unique<LogicalSeqScan>(stmt->from_tables[0]);
        
        // 添加WHERE过滤条件
        if (stmt->where_clause) {
            auto filter_predicate = CloneExpression(stmt->where_clause.get());
            plan = std::make_unique<LogicalFilter>(std::move(plan), std::move(filter_predicate));
        }
        
        // 添加投影
        std::vector<std::unique_ptr<Expression>> project_exprs;
        for (const auto& expr : stmt->select_list) {
            project_exprs.push_back(CloneExpression(expr.get()));
        }
        plan = std::make_unique<LogicalProject>(std::move(plan), std::move(project_exprs));
    }
    
    return plan;
}

std::unique_ptr<LogicalOperator> ExecutionPlanGenerator::GenerateDeletePlan(const DeleteStatement* stmt) {
    std::unique_ptr<Expression> where_copy = nullptr;
    if (stmt->where_clause) {
        where_copy = CloneExpression(stmt->where_clause.get());
    }
    
    return std::make_unique<LogicalDelete>(stmt->table_name, std::move(where_copy));
}

Value ExecutionPlanGenerator::EvaluateExpression(const Expression* expr) {
    if (auto literal_expr = dynamic_cast<const LiteralExpression*>(expr)) {
        return literal_expr->value;
    }
    
    // 对于非字面量表达式，暂时返回无效值
    // 在实际执行时会进行计算
    return Value();
}

std::unique_ptr<Expression> ExecutionPlanGenerator::CloneExpression(const Expression* expr) {
    if (auto literal_expr = dynamic_cast<const LiteralExpression*>(expr)) {
        return std::make_unique<LiteralExpression>(literal_expr->value);
    } else if (auto column_expr = dynamic_cast<const ColumnExpression*>(expr)) {
        if (!column_expr->table_name.empty()) {
            return std::make_unique<ColumnExpression>(column_expr->table_name, column_expr->column_name);
        } else {
            return std::make_unique<ColumnExpression>(column_expr->column_name);
        }
    } else if (auto binary_expr = dynamic_cast<const BinaryExpression*>(expr)) {
        auto left = CloneExpression(binary_expr->left.get());
        auto right = CloneExpression(binary_expr->right.get());
        return std::make_unique<BinaryExpression>(std::move(left), binary_expr->op, std::move(right));
    }
    
    return nullptr;
}

} // namespace misql