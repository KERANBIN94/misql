#pragma once

#include "sql/ast.h"
#include "common/types.h"
#include <memory>
#include <vector>
#include <string>

namespace misql {

// 逻辑算子基类
class LogicalOperator {
public:
    virtual ~LogicalOperator() = default;
    virtual std::string ToString() const = 0;
    virtual std::string ToJSON() const = 0;
};

// CREATE TABLE算子
class LogicalCreateTable : public LogicalOperator {
public:
    std::string table_name;
    std::vector<ColumnDef> columns;
    
    LogicalCreateTable(const std::string& name, const std::vector<ColumnDef>& cols)
        : table_name(name), columns(cols) {}
    
    std::string ToString() const override;
    std::string ToJSON() const override;
};

// INSERT算子
class LogicalInsert : public LogicalOperator {
public:
    std::string table_name;
    std::vector<std::string> columns;
    std::vector<std::vector<Value>> values;
    
    LogicalInsert(const std::string& table, const std::vector<std::string>& cols,
                  const std::vector<std::vector<Value>>& vals)
        : table_name(table), columns(cols), values(vals) {}
    
    std::string ToString() const override;
    std::string ToJSON() const override;
};

// 顺序扫描算子
class LogicalSeqScan : public LogicalOperator {
public:
    std::string table_name;
    
    explicit LogicalSeqScan(const std::string& table) : table_name(table) {}
    
    std::string ToString() const override;
    std::string ToJSON() const override;
};

// 过滤算子
class LogicalFilter : public LogicalOperator {
public:
    std::unique_ptr<LogicalOperator> child;
    std::unique_ptr<Expression> predicate;
    
    LogicalFilter(std::unique_ptr<LogicalOperator> ch, std::unique_ptr<Expression> pred)
        : child(std::move(ch)), predicate(std::move(pred)) {}
    
    std::string ToString() const override;
    std::string ToJSON() const override;
};

// 投影算子
class LogicalProject : public LogicalOperator {
public:
    std::unique_ptr<LogicalOperator> child;
    std::vector<std::unique_ptr<Expression>> expressions;
    
    LogicalProject(std::unique_ptr<LogicalOperator> ch, std::vector<std::unique_ptr<Expression>> exprs)
        : child(std::move(ch)), expressions(std::move(exprs)) {}
    
    std::string ToString() const override;
    std::string ToJSON() const override;
};

// DELETE算子
class LogicalDelete : public LogicalOperator {
public:
    std::string table_name;
    std::unique_ptr<Expression> where_clause;
    
    LogicalDelete(const std::string& table, std::unique_ptr<Expression> where)
        : table_name(table), where_clause(std::move(where)) {}
    
    std::string ToString() const override;
    std::string ToJSON() const override;
};

// 执行计划生成器
class ExecutionPlanGenerator {
private:
    // 表达式深拷贝辅助方法
    std::unique_ptr<Expression> CloneExpression(const Expression* expr);
    
public:
    ExecutionPlanGenerator() = default;
    
    std::unique_ptr<LogicalOperator> GeneratePlan(const Statement* stmt);
    
private:
    std::unique_ptr<LogicalOperator> GenerateCreateTablePlan(const CreateTableStatement* stmt);
    std::unique_ptr<LogicalOperator> GenerateInsertPlan(const InsertStatement* stmt);
    std::unique_ptr<LogicalOperator> GenerateSelectPlan(const SelectStatement* stmt);
    std::unique_ptr<LogicalOperator> GenerateDeletePlan(const DeleteStatement* stmt);
    
    // 将表达式转换为值（用于INSERT）
    Value EvaluateExpression(const Expression* expr);
};

} // namespace misql