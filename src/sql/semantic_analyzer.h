#pragma once

#include "sql/ast.h"
#include "catalog/catalog.h"
#include "common/types.h"
#include <vector>
#include <memory>

namespace misql {

class SemanticAnalyzer {
private:
    Catalog* catalog_;
    std::vector<Error> errors_;
    
    void AddError(ErrorType type, const std::string& message);
    
    // 表达式语义检查
    DataType AnalyzeExpression(const Expression* expr, const std::vector<std::string>& table_names);
    DataType AnalyzeLiteralExpression(const LiteralExpression* expr);
    DataType AnalyzeColumnExpression(const ColumnExpression* expr, const std::vector<std::string>& table_names);
    DataType AnalyzeBinaryExpression(const BinaryExpression* expr, const std::vector<std::string>& table_names);
    
    // 语句语义检查
    bool AnalyzeCreateTableStatement(const CreateTableStatement* stmt);
    bool AnalyzeInsertStatement(const InsertStatement* stmt);
    bool AnalyzeSelectStatement(const SelectStatement* stmt);
    bool AnalyzeDeleteStatement(const DeleteStatement* stmt);
    
    // 辅助方法
    bool CheckTypesCompatible(DataType left, DataType right, BinaryExpression::OpType op);
    const TableInfo* FindTableWithColumn(const std::string& column_name, const std::vector<std::string>& table_names);
    
public:
    explicit SemanticAnalyzer(Catalog* catalog);
    
    bool Analyze(const std::vector<std::unique_ptr<Statement>>& statements);
    const std::vector<Error>& GetErrors() const { return errors_; }
    
    void ClearErrors() { errors_.clear(); }
};

} // namespace misql