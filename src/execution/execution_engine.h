#pragma once

#include "sql/execution_plan.h"
#include "storage/storage_engine.h"
#include "catalog/catalog.h"
#include "common/types.h"
#include <memory>
#include <vector>

namespace misql {

// 执行结果
struct ExecutionResult {
    bool success;
    std::string message;
    std::vector<Record> records;  // 对于SELECT查询

    ExecutionResult(bool s = false, const std::string& msg = "")
        : success(s), message(msg) {}
};

// 物理算子基类
class PhysicalOperator {
public:
    virtual ~PhysicalOperator() = default;
    virtual ExecutionResult Execute() = 0;
    virtual std::string ToString() const = 0;
};

// CREATE TABLE物理算子
class PhysicalCreateTable : public PhysicalOperator {
private:
    std::string table_name_;
    std::vector<ColumnDef> columns_;
    Catalog* catalog_;
    StorageEngine* storage_engine_;

public:
    PhysicalCreateTable(const std::string& table_name,
                       const std::vector<ColumnDef>& columns,
                       Catalog* catalog, StorageEngine* storage_engine);

    ExecutionResult Execute() override;
    std::string ToString() const override;
};

// INSERT物理算子
class PhysicalInsert : public PhysicalOperator {
private:
    std::string table_name_;
    std::vector<std::string> columns_;
    std::vector<std::vector<Value>> values_;
    Catalog* catalog_;
    StorageEngine* storage_engine_;

public:
    PhysicalInsert(const std::string& table_name,
                   const std::vector<std::string>& columns,
                   const std::vector<std::vector<Value>>& values,
                   Catalog* catalog, StorageEngine* storage_engine);

    ExecutionResult Execute() override;
    std::string ToString() const override;
};

// 顺序扫描物理算子
class PhysicalSeqScan : public PhysicalOperator {
private:
    std::string table_name_;
    Catalog* catalog_;
    StorageEngine* storage_engine_;

public:
    PhysicalSeqScan(const std::string& table_name,
                    Catalog* catalog, StorageEngine* storage_engine);

    ExecutionResult Execute() override;
    std::string ToString() const override;
};

// 过滤物理算子
class PhysicalFilter : public PhysicalOperator {
private:
    std::unique_ptr<PhysicalOperator> child_;
    std::unique_ptr<Expression> predicate_;
    Catalog* catalog_;
    std::string table_name_;

public:
    PhysicalFilter(std::unique_ptr<PhysicalOperator> child,
                   std::unique_ptr<Expression> predicate,
                   Catalog* catalog, const std::string& table_name);

    ExecutionResult Execute() override;
    std::string ToString() const override;

private:
    bool EvaluatePredicate(const Record& record);
    Value EvaluateExpression(const Expression* expr, const Record& record);
};

// 投影物理算子
class PhysicalProject : public PhysicalOperator {
private:
    std::unique_ptr<PhysicalOperator> child_;
    std::vector<std::unique_ptr<Expression>> expressions_;
    Catalog* catalog_;
    std::string table_name_;  // 需要表名来获取架构信息

public:
    PhysicalProject(std::unique_ptr<PhysicalOperator> child,
                    std::vector<std::unique_ptr<Expression>> expressions,
                    Catalog* catalog, const std::string& table_name);

    ExecutionResult Execute() override;
    std::string ToString() const override;

private:
    Record ProjectRecord(const Record& record);
    Value EvaluateExpression(const Expression* expr, const Record& record);
};

// DELETE物理算子
class PhysicalDelete : public PhysicalOperator {
private:
    std::string table_name_;
    std::unique_ptr<Expression> where_clause_;
    Catalog* catalog_;
    StorageEngine* storage_engine_;

public:
    PhysicalDelete(const std::string& table_name,
                   std::unique_ptr<Expression> where_clause,
                   Catalog* catalog, StorageEngine* storage_engine);

    ExecutionResult Execute() override;
    std::string ToString() const override;
};

// 执行引擎
class ExecutionEngine {
private:
    Catalog* catalog_;
    StorageEngine* storage_engine_;

    std::unique_ptr<Expression> CloneExpression(const Expression* expr);

public:
    ExecutionEngine(Catalog* catalog, StorageEngine* storage_engine);

    // 执行逻辑计划
    ExecutionResult Execute(const LogicalOperator* logical_plan);

private:
    std::unique_ptr<PhysicalOperator> ConvertToPhysical(const LogicalOperator* logical_op);
    std::unique_ptr<PhysicalOperator> ConvertCreateTable(const LogicalCreateTable* logical_op);
    std::unique_ptr<PhysicalOperator> ConvertInsert(const LogicalInsert* logical_op);
    std::unique_ptr<PhysicalOperator> ConvertSeqScan(const LogicalSeqScan* logical_op);
    std::unique_ptr<PhysicalOperator> ConvertFilter(const LogicalFilter* logical_op);
    std::unique_ptr<PhysicalOperator> ConvertProject(const LogicalProject* logical_op);
    std::unique_ptr<PhysicalOperator> ConvertDelete(const LogicalDelete* logical_op);

    // 辅助方法
    std::string ExtractTableName(const LogicalOperator* logical_op);
};

} // namespace misql