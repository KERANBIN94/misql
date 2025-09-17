#include "sql/parser.h"
#include <iostream>

namespace misql {

Parser::Parser(const std::vector<Token>& tokens) : tokens_(tokens), pos_(0) {}

const Token& Parser::CurrentToken() {
    if (pos_ >= tokens_.size()) {
        static Token eof_token(TokenType::EOF_TOKEN, "", 0, 0);
        return eof_token;
    }
    return tokens_[pos_];
}

const Token& Parser::PeekToken() {
    if (pos_ + 1 >= tokens_.size()) {
        static Token eof_token(TokenType::EOF_TOKEN, "", 0, 0);
        return eof_token;
    }
    return tokens_[pos_ + 1];
}

void Parser::Advance() {
    if (pos_ < tokens_.size()) {
        pos_++;
    }
}

bool Parser::Match(TokenType type) {
    return CurrentToken().type == type;
}

bool Parser::Consume(TokenType type, const std::string& error_msg) {
    if (Match(type)) {
        Advance();
        return true;
    } else {
        AddError(error_msg);
        return false;
    }
}

void Parser::AddError(const std::string& message) {
    const Token& token = CurrentToken();
    errors_.emplace_back(ErrorType::SYNTAX_ERROR, token.line, token.column, message);
}

std::vector<std::unique_ptr<Statement>> Parser::Parse() {
    std::vector<std::unique_ptr<Statement>> statements;
    
    while (!Match(TokenType::EOF_TOKEN)) {
        auto stmt = ParseStatement();
        if (stmt) {
            statements.push_back(std::move(stmt));
        }
        
        // 跳过分号
        if (Match(TokenType::SEMICOLON)) {
            Advance();
        }
    }
    
    return statements;
}

std::unique_ptr<Statement> Parser::ParseStatement() {
    switch (CurrentToken().type) {
        case TokenType::CREATE:
            return ParseCreateTable();
        case TokenType::INSERT:
            return ParseInsert();
        case TokenType::SELECT:
            return ParseSelect();
        case TokenType::DELETE:
            return ParseDelete();
        default:
            AddError("Expected CREATE, INSERT, SELECT, or DELETE");
            Advance(); // 跳过错误token
            return nullptr;
    }
}

std::unique_ptr<CreateTableStatement> Parser::ParseCreateTable() {
    Consume(TokenType::CREATE, "Expected CREATE");
    Consume(TokenType::TABLE, "Expected TABLE");
    
    if (!Match(TokenType::IDENTIFIER)) {
        AddError("Expected table name");
        return nullptr;
    }
    
    std::string table_name = CurrentToken().value;
    Advance();
    
    Consume(TokenType::LEFT_PAREN, "Expected '('");
    
    std::vector<ColumnDef> columns;
    
    do {
        if (!Match(TokenType::IDENTIFIER)) {
            AddError("Expected column name");
            break;
        }
        
        std::string column_name = CurrentToken().value;
        Advance();
        
        DataType type = ParseDataType();
        if (type == DataType::INVALID) {
            AddError("Expected column type");
            break;
        }
        
        size_t max_length = 0;
        if (type == DataType::VARCHAR) {
            Consume(TokenType::LEFT_PAREN, "Expected '(' after VARCHAR");
            if (Match(TokenType::INTEGER_LITERAL)) {
                max_length = std::stoul(CurrentToken().value);
                Advance();
            } else {
                AddError("Expected length for VARCHAR");
            }
            Consume(TokenType::RIGHT_PAREN, "Expected ')'");
        }
        
        columns.emplace_back(column_name, type, max_length);
        
        if (Match(TokenType::COMMA)) {
            Advance();
        } else {
            break;
        }
    } while (true);
    
    Consume(TokenType::RIGHT_PAREN, "Expected ')'");
    
    return std::make_unique<CreateTableStatement>(table_name, columns);
}

std::unique_ptr<InsertStatement> Parser::ParseInsert() {
    Consume(TokenType::INSERT, "Expected INSERT");
    Consume(TokenType::INTO, "Expected INTO");
    
    if (!Match(TokenType::IDENTIFIER)) {
        AddError("Expected table name");
        return nullptr;
    }
    
    std::string table_name = CurrentToken().value;
    Advance();
    
    auto stmt = std::make_unique<InsertStatement>(table_name);
    
    // 可选的列名列表
    if (Match(TokenType::LEFT_PAREN)) {
        Advance();
        
        do {
            if (Match(TokenType::IDENTIFIER)) {
                stmt->columns.push_back(CurrentToken().value);
                Advance();
            } else {
                AddError("Expected column name");
                break;
            }
            
            if (Match(TokenType::COMMA)) {
                Advance();
            } else {
                break;
            }
        } while (true);
        
        Consume(TokenType::RIGHT_PAREN, "Expected ')'");
    }
    
    Consume(TokenType::VALUES, "Expected VALUES");
    
    // 解析值列表
    do {
        Consume(TokenType::LEFT_PAREN, "Expected '('");
        
        std::vector<std::unique_ptr<Expression>> row_values;
        
        do {
            auto expr = ParseExpression();
            if (expr) {
                row_values.push_back(std::move(expr));
            }
            
            if (Match(TokenType::COMMA)) {
                Advance();
            } else {
                break;
            }
        } while (true);
        
        stmt->values.push_back(std::move(row_values));
        
        Consume(TokenType::RIGHT_PAREN, "Expected ')'");
        
        if (Match(TokenType::COMMA)) {
            Advance();
        } else {
            break;
        }
    } while (true);
    
    return stmt;
}

std::unique_ptr<SelectStatement> Parser::ParseSelect() {
    Consume(TokenType::SELECT, "Expected SELECT");
    
    auto stmt = std::make_unique<SelectStatement>();
    
    // 解析SELECT列表
    do {
        auto expr = ParseExpression();
        if (expr) {
            stmt->select_list.push_back(std::move(expr));
        }
        
        if (Match(TokenType::COMMA)) {
            Advance();
        } else {
            break;
        }
    } while (true);
    
    // FROM子句
    if (Match(TokenType::FROM)) {
        Advance();
        
        do {
            if (Match(TokenType::IDENTIFIER)) {
                stmt->from_tables.push_back(CurrentToken().value);
                Advance();
            } else {
                AddError("Expected table name");
                break;
            }
            
            if (Match(TokenType::COMMA)) {
                Advance();
            } else {
                break;
            }
        } while (true);
    }
    
    // WHERE子句
    if (Match(TokenType::WHERE)) {
        Advance();
        stmt->where_clause = ParseExpression();
    }
    
    return stmt;
}

std::unique_ptr<DeleteStatement> Parser::ParseDelete() {
    Consume(TokenType::DELETE, "Expected DELETE");
    Consume(TokenType::FROM, "Expected FROM");
    
    if (!Match(TokenType::IDENTIFIER)) {
        AddError("Expected table name");
        return nullptr;
    }
    
    std::string table_name = CurrentToken().value;
    Advance();
    
    auto stmt = std::make_unique<DeleteStatement>(table_name);
    
    // WHERE子句
    if (Match(TokenType::WHERE)) {
        Advance();
        stmt->where_clause = ParseExpression();
    }
    
    return stmt;
}

std::unique_ptr<Expression> Parser::ParseExpression() {
    return ParseOrExpression();
}

std::unique_ptr<Expression> Parser::ParseOrExpression() {
    auto left = ParseAndExpression();
    
    while (Match(TokenType::OR)) {
        auto op = TokenTypeToBinaryOp(CurrentToken().type);
        Advance();
        auto right = ParseAndExpression();
        left = std::make_unique<BinaryExpression>(std::move(left), op, std::move(right));
    }
    
    return left;
}

std::unique_ptr<Expression> Parser::ParseAndExpression() {
    auto left = ParseComparisonExpression();
    
    while (Match(TokenType::AND)) {
        auto op = TokenTypeToBinaryOp(CurrentToken().type);
        Advance();
        auto right = ParseComparisonExpression();
        left = std::make_unique<BinaryExpression>(std::move(left), op, std::move(right));
    }
    
    return left;
}

std::unique_ptr<Expression> Parser::ParseComparisonExpression() {
    auto left = ParseArithmeticExpression();
    
    if (Match(TokenType::EQUAL) || Match(TokenType::NOT_EQUAL) || 
        Match(TokenType::LESS_THAN) || Match(TokenType::GREATER_THAN) ||
        Match(TokenType::LESS_EQUAL) || Match(TokenType::GREATER_EQUAL)) {
        
        auto op = TokenTypeToBinaryOp(CurrentToken().type);
        Advance();
        auto right = ParseArithmeticExpression();
        return std::make_unique<BinaryExpression>(std::move(left), op, std::move(right));
    }
    
    return left;
}

std::unique_ptr<Expression> Parser::ParseArithmeticExpression() {
    auto left = ParseTermExpression();
    
    while (Match(TokenType::PLUS) || Match(TokenType::MINUS)) {
        auto op = TokenTypeToBinaryOp(CurrentToken().type);
        Advance();
        auto right = ParseTermExpression();
        left = std::make_unique<BinaryExpression>(std::move(left), op, std::move(right));
    }
    
    return left;
}

std::unique_ptr<Expression> Parser::ParseTermExpression() {
    auto left = ParseFactorExpression();
    
    while (Match(TokenType::MULTIPLY) || Match(TokenType::DIVIDE)) {
        auto op = TokenTypeToBinaryOp(CurrentToken().type);
        Advance();
        auto right = ParseFactorExpression();
        left = std::make_unique<BinaryExpression>(std::move(left), op, std::move(right));
    }
    
    return left;
}

std::unique_ptr<Expression> Parser::ParseFactorExpression() {
    if (Match(TokenType::NOT)) {
        Advance();
        // 简单处理，实际应该创建一元操作符
        return ParsePrimaryExpression();
    }
    
    return ParsePrimaryExpression();
}

std::unique_ptr<Expression> Parser::ParsePrimaryExpression() {
    if (Match(TokenType::INTEGER_LITERAL)) {
        int value = std::stoi(CurrentToken().value);
        Advance();
        return std::make_unique<LiteralExpression>(Value(value));
    }
    
    if (Match(TokenType::STRING_LITERAL)) {
        std::string value = CurrentToken().value;
        Advance();
        return std::make_unique<LiteralExpression>(Value(value));
    }
    
    if (Match(TokenType::BOOLEAN_LITERAL)) {
        bool value = (CurrentToken().value == "TRUE");
        Advance();
        return std::make_unique<LiteralExpression>(Value(value));
    }
    
    if (Match(TokenType::IDENTIFIER)) {
        std::string name = CurrentToken().value;
        Advance();
        
        // 检查是否为table.column格式
        if (Match(TokenType::MULTIPLY)) { // 用*代替.，因为词法分析器还没支持.
            Advance();
            if (Match(TokenType::IDENTIFIER)) {
                std::string column = CurrentToken().value;
                Advance();
                return std::make_unique<ColumnExpression>(name, column);
            }
        }
        
        return std::make_unique<ColumnExpression>(name);
    }
    
    if (Match(TokenType::LEFT_PAREN)) {
        Advance();
        auto expr = ParseExpression();
        Consume(TokenType::RIGHT_PAREN, "Expected ')'");
        return expr;
    }
    
    AddError("Expected expression");
    return nullptr;
}

DataType Parser::ParseDataType() {
    switch (CurrentToken().type) {
        case TokenType::INTEGER_KW:
            Advance();
            return DataType::INTEGER;
        case TokenType::VARCHAR:
            Advance();
            return DataType::VARCHAR;
        case TokenType::BOOLEAN_KW:
            Advance();
            return DataType::BOOLEAN;
        default:
            return DataType::INVALID;
    }
}

BinaryExpression::OpType Parser::TokenTypeToBinaryOp(TokenType type) {
    switch (type) {
        case TokenType::EQUAL: return BinaryExpression::OpType::EQUAL;
        case TokenType::NOT_EQUAL: return BinaryExpression::OpType::NOT_EQUAL;
        case TokenType::LESS_THAN: return BinaryExpression::OpType::LESS_THAN;
        case TokenType::GREATER_THAN: return BinaryExpression::OpType::GREATER_THAN;
        case TokenType::LESS_EQUAL: return BinaryExpression::OpType::LESS_EQUAL;
        case TokenType::GREATER_EQUAL: return BinaryExpression::OpType::GREATER_EQUAL;
        case TokenType::PLUS: return BinaryExpression::OpType::PLUS;
        case TokenType::MINUS: return BinaryExpression::OpType::MINUS;
        case TokenType::MULTIPLY: return BinaryExpression::OpType::MULTIPLY;
        case TokenType::DIVIDE: return BinaryExpression::OpType::DIVIDE;
        case TokenType::AND: return BinaryExpression::OpType::AND;
        case TokenType::OR: return BinaryExpression::OpType::OR;
        default: return BinaryExpression::OpType::EQUAL; // 默认值
    }
}

} // namespace misql