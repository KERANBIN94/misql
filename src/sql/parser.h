#pragma once

#include "sql/lexer.h"
#include "sql/ast.h"
#include "common/types.h"
#include <memory>
#include <vector>

namespace misql {

class Parser {
private:
    std::vector<Token> tokens_;
    size_t pos_;
    std::vector<Error> errors_;
    
    const Token& CurrentToken();
    const Token& PeekToken();
    void Advance();
    bool Match(TokenType type);
    bool Consume(TokenType type, const std::string& error_msg);
    
    void AddError(const std::string& message);
    
    // 解析方法
    std::unique_ptr<Statement> ParseStatement();
    std::unique_ptr<CreateTableStatement> ParseCreateTable();
    std::unique_ptr<InsertStatement> ParseInsert();
    std::unique_ptr<SelectStatement> ParseSelect();
    std::unique_ptr<DeleteStatement> ParseDelete();
    
    // 表达式解析
    std::unique_ptr<Expression> ParseExpression();
    std::unique_ptr<Expression> ParseOrExpression();
    std::unique_ptr<Expression> ParseAndExpression();
    std::unique_ptr<Expression> ParseComparisonExpression();
    std::unique_ptr<Expression> ParseArithmeticExpression();
    std::unique_ptr<Expression> ParseTermExpression();
    std::unique_ptr<Expression> ParseFactorExpression();
    std::unique_ptr<Expression> ParsePrimaryExpression();
    
    // 辅助方法
    DataType ParseDataType();
    BinaryExpression::OpType TokenTypeToBinaryOp(TokenType type);
    
public:
    explicit Parser(const std::vector<Token>& tokens);
    
    std::vector<std::unique_ptr<Statement>> Parse();
    const std::vector<Error>& GetErrors() const { return errors_; }
};

} // namespace misql