#pragma once

#include "common/types.h"
#include <memory>
#include <vector>

namespace misql {

// AST节点基类
class ASTNode {
public:
    virtual ~ASTNode() = default;
    virtual std::string ToString() const = 0;
};

// 表达式基类
class Expression : public ASTNode {
public:
    virtual ~Expression() = default;
};

// 字面量表达式
class LiteralExpression : public Expression {
public:
    Value value;
    
    explicit LiteralExpression(const Value& val) : value(val) {}
    std::string ToString() const override;
};

// 列引用表达式
class ColumnExpression : public Expression {
public:
    std::string table_name;  // 可选的表名
    std::string column_name;
    
    ColumnExpression(const std::string& table, const std::string& column)
        : table_name(table), column_name(column) {}
    
    explicit ColumnExpression(const std::string& column)
        : column_name(column) {}
        
    std::string ToString() const override;
};

// 二元操作表达式
class BinaryExpression : public Expression {
public:
    enum class OpType {
        EQUAL, NOT_EQUAL, LESS_THAN, GREATER_THAN, LESS_EQUAL, GREATER_EQUAL,
        PLUS, MINUS, MULTIPLY, DIVIDE, AND, OR
    };
    
    std::unique_ptr<Expression> left;
    std::unique_ptr<Expression> right;
    OpType op;
    
    BinaryExpression(std::unique_ptr<Expression> l, OpType o, std::unique_ptr<Expression> r)
        : left(std::move(l)), right(std::move(r)), op(o) {}
        
    std::string ToString() const override;
    static std::string OpTypeToString(OpType op);
};

// SQL语句基类
class Statement : public ASTNode {
public:
    virtual ~Statement() = default;
};

// CREATE TABLE语句
class CreateTableStatement : public Statement {
public:
    std::string table_name;
    std::vector<ColumnDef> columns;
    
    CreateTableStatement(const std::string& name, const std::vector<ColumnDef>& cols)
        : table_name(name), columns(cols) {}
        
    std::string ToString() const override;
};

// INSERT语句
class InsertStatement : public Statement {
public:
    std::string table_name;
    std::vector<std::string> columns;  // 可选的列名列表
    std::vector<std::vector<std::unique_ptr<Expression>>> values;
    
    InsertStatement(const std::string& table) : table_name(table) {}
    
    std::string ToString() const override;
};

// SELECT语句
class SelectStatement : public Statement {
public:
    std::vector<std::unique_ptr<Expression>> select_list;
    std::vector<std::string> from_tables;
    std::unique_ptr<Expression> where_clause;
    
    SelectStatement() = default;
    
    std::string ToString() const override;
};

// DELETE语句
class DeleteStatement : public Statement {
public:
    std::string table_name;
    std::unique_ptr<Expression> where_clause;
    
    explicit DeleteStatement(const std::string& table) : table_name(table) {}
    
    std::string ToString() const override;
};

} // namespace misql