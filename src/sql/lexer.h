#pragma once

#include "common/types.h"
#include <string>
#include <vector>
#include <unordered_map>

namespace misql {

// Token类型
enum class TokenType {
    // 关键字
    SELECT, FROM, WHERE, CREATE, TABLE, INSERT, INTO, DELETE, VALUES,
    INTEGER_KW, VARCHAR, BOOLEAN_KW, 
    
    // 标识符和字面量
    IDENTIFIER, INTEGER_LITERAL, STRING_LITERAL, BOOLEAN_LITERAL,
    
    // 运算符
    EQUAL, NOT_EQUAL, LESS_THAN, GREATER_THAN, LESS_EQUAL, GREATER_EQUAL,
    PLUS, MINUS, MULTIPLY, DIVIDE,
    AND, OR, NOT,
    
    // 分隔符
    COMMA, SEMICOLON, LEFT_PAREN, RIGHT_PAREN,
    
    // 其他
    EOF_TOKEN, INVALID
};

// Token结构
struct Token {
    TokenType type;
    std::string value;
    size_t line;
    size_t column;
    
    Token(TokenType t, const std::string& v, size_t l, size_t c)
        : type(t), value(v), line(l), column(c) {}
};

class Lexer {
private:
    std::string input_;
    size_t pos_;
    size_t line_;
    size_t column_;
    std::vector<Error> errors_;
    
    static std::unordered_map<std::string, TokenType> keywords_;
    
    char CurrentChar();
    char PeekChar();
    void Advance();
    void SkipWhitespace();
    Token ScanString();
    Token ScanNumber();
    Token ScanIdentifier();
    Token ScanOperator();
    
public:
    explicit Lexer(const std::string& input);
    
    std::vector<Token> Tokenize();
    const std::vector<Error>& GetErrors() const { return errors_; }
    
    // 获取Token类型名称（用于调试）
    static std::string TokenTypeToString(TokenType type);
};

} // namespace misql