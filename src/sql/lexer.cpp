#include "sql/lexer.h"
#include <cctype>
#include <iostream>

namespace misql {

// 关键字映射
std::unordered_map<std::string, TokenType> Lexer::keywords_ = {
    {"SELECT", TokenType::SELECT},
    {"FROM", TokenType::FROM},
    {"WHERE", TokenType::WHERE},
    {"CREATE", TokenType::CREATE},
    {"TABLE", TokenType::TABLE},
    {"INSERT", TokenType::INSERT},
    {"INTO", TokenType::INTO},
    {"DELETE", TokenType::DELETE},
    {"VALUES", TokenType::VALUES},
    {"INTEGER", TokenType::INTEGER_KW},
    {"VARCHAR", TokenType::VARCHAR},
    {"BOOLEAN", TokenType::BOOLEAN_KW},
    {"AND", TokenType::AND},
    {"OR", TokenType::OR},
    {"NOT", TokenType::NOT},
    {"TRUE", TokenType::BOOLEAN_LITERAL},
    {"FALSE", TokenType::BOOLEAN_LITERAL}
};

Lexer::Lexer(const std::string& input) 
    : input_(input), pos_(0), line_(1), column_(1) {}

char Lexer::CurrentChar() {
    if (pos_ >= input_.length()) {
        return '\0';
    }
    return input_[pos_];
}

char Lexer::PeekChar() {
    if (pos_ + 1 >= input_.length()) {
        return '\0';
    }
    return input_[pos_ + 1];
}

void Lexer::Advance() {
    if (pos_ < input_.length()) {
        if (input_[pos_] == '\n') {
            line_++;
            column_ = 1;
        } else {
            column_++;
        }
        pos_++;
    }
}

void Lexer::SkipWhitespace() {
    while (std::isspace(CurrentChar())) {
        Advance();
    }
}

Token Lexer::ScanString() {
    size_t start_line = line_;
    size_t start_column = column_;
    std::string value;
    
    Advance(); // 跳过开始的引号
    
    while (CurrentChar() != '\0' && CurrentChar() != '\'') {
        if (CurrentChar() == '\\') {
            Advance();
            if (CurrentChar() == '\0') break;
            
            switch (CurrentChar()) {
                case 'n': value += '\n'; break;
                case 't': value += '\t'; break;
                case 'r': value += '\r'; break;
                case '\\': value += '\\'; break;
                case '\'': value += '\''; break;
                default:
                    value += CurrentChar();
                    break;
            }
        } else {
            value += CurrentChar();
        }
        Advance();
    }
    
    if (CurrentChar() == '\'') {
        Advance(); // 跳过结束的引号
        return Token(TokenType::STRING_LITERAL, value, start_line, start_column);
    } else {
        errors_.emplace_back(ErrorType::LEXICAL_ERROR, start_line, start_column, 
                           "Unterminated string literal");
        return Token(TokenType::INVALID, value, start_line, start_column);
    }
}

Token Lexer::ScanNumber() {
    size_t start_line = line_;
    size_t start_column = column_;
    std::string value;
    
    while (std::isdigit(CurrentChar())) {
        value += CurrentChar();
        Advance();
    }
    
    return Token(TokenType::INTEGER_LITERAL, value, start_line, start_column);
}

Token Lexer::ScanIdentifier() {
    size_t start_line = line_;
    size_t start_column = column_;
    std::string value;
    
    while (std::isalnum(CurrentChar()) || CurrentChar() == '_') {
        value += std::toupper(CurrentChar());
        Advance();
    }
    
    // 检查是否为关键字
    auto it = keywords_.find(value);
    TokenType type = (it != keywords_.end()) ? it->second : TokenType::IDENTIFIER;
    
    return Token(type, value, start_line, start_column);
}

Token Lexer::ScanOperator() {
    size_t start_line = line_;
    size_t start_column = column_;
    char ch = CurrentChar();
    
    switch (ch) {
        case '=':
            Advance();
            return Token(TokenType::EQUAL, "=", start_line, start_column);
        case '<':
            Advance();
            if (CurrentChar() == '=') {
                Advance();
                return Token(TokenType::LESS_EQUAL, "<=", start_line, start_column);
            } else if (CurrentChar() == '>') {
                Advance();
                return Token(TokenType::NOT_EQUAL, "<>", start_line, start_column);
            }
            return Token(TokenType::LESS_THAN, "<", start_line, start_column);
        case '>':
            Advance();
            if (CurrentChar() == '=') {
                Advance();
                return Token(TokenType::GREATER_EQUAL, ">=", start_line, start_column);
            }
            return Token(TokenType::GREATER_THAN, ">", start_line, start_column);
        case '!':
            Advance();
            if (CurrentChar() == '=') {
                Advance();
                return Token(TokenType::NOT_EQUAL, "!=", start_line, start_column);
            }
            return Token(TokenType::NOT, "!", start_line, start_column);
        case '+':
            Advance();
            return Token(TokenType::PLUS, "+", start_line, start_column);
        case '-':
            Advance();
            return Token(TokenType::MINUS, "-", start_line, start_column);
        case '*':
            Advance();
            return Token(TokenType::MULTIPLY, "*", start_line, start_column);
        case '/':
            Advance();
            return Token(TokenType::DIVIDE, "/", start_line, start_column);
        case ',':
            Advance();
            return Token(TokenType::COMMA, ",", start_line, start_column);
        case ';':
            Advance();
            return Token(TokenType::SEMICOLON, ";", start_line, start_column);
        case '(':
            Advance();
            return Token(TokenType::LEFT_PAREN, "(", start_line, start_column);
        case ')':
            Advance();
            return Token(TokenType::RIGHT_PAREN, ")", start_line, start_column);
        default:
            errors_.emplace_back(ErrorType::LEXICAL_ERROR, start_line, start_column,
                               std::string("Unexpected character: ") + ch);
            Advance();
            return Token(TokenType::INVALID, std::string(1, ch), start_line, start_column);
    }
}

std::vector<Token> Lexer::Tokenize() {
    std::vector<Token> tokens;
    
    while (CurrentChar() != '\0') {
        SkipWhitespace();
        
        if (CurrentChar() == '\0') break;
        
        char ch = CurrentChar();
        
        if (ch == '\'') {
            tokens.push_back(ScanString());
        } else if (std::isdigit(ch)) {
            tokens.push_back(ScanNumber());
        } else if (std::isalpha(ch) || ch == '_') {
            tokens.push_back(ScanIdentifier());
        } else {
            tokens.push_back(ScanOperator());
        }
    }
    
    tokens.emplace_back(TokenType::EOF_TOKEN, "", line_, column_);
    return tokens;
}

std::string Lexer::TokenTypeToString(TokenType type) {
    switch (type) {
        case TokenType::SELECT: return "SELECT";
        case TokenType::FROM: return "FROM";
        case TokenType::WHERE: return "WHERE";
        case TokenType::CREATE: return "CREATE";
        case TokenType::TABLE: return "TABLE";
        case TokenType::INSERT: return "INSERT";
        case TokenType::INTO: return "INTO";
        case TokenType::DELETE: return "DELETE";
        case TokenType::VALUES: return "VALUES";
        case TokenType::INTEGER_KW: return "INTEGER";
        case TokenType::VARCHAR: return "VARCHAR";
        case TokenType::BOOLEAN_KW: return "BOOLEAN";
        case TokenType::IDENTIFIER: return "IDENTIFIER";
        case TokenType::INTEGER_LITERAL: return "INTEGER_LITERAL";
        case TokenType::STRING_LITERAL: return "STRING_LITERAL";
        case TokenType::BOOLEAN_LITERAL: return "BOOLEAN_LITERAL";
        case TokenType::EQUAL: return "EQUAL";
        case TokenType::NOT_EQUAL: return "NOT_EQUAL";
        case TokenType::LESS_THAN: return "LESS_THAN";
        case TokenType::GREATER_THAN: return "GREATER_THAN";
        case TokenType::LESS_EQUAL: return "LESS_EQUAL";
        case TokenType::GREATER_EQUAL: return "GREATER_EQUAL";
        case TokenType::PLUS: return "PLUS";
        case TokenType::MINUS: return "MINUS";
        case TokenType::MULTIPLY: return "MULTIPLY";
        case TokenType::DIVIDE: return "DIVIDE";
        case TokenType::AND: return "AND";
        case TokenType::OR: return "OR";
        case TokenType::NOT: return "NOT";
        case TokenType::COMMA: return "COMMA";
        case TokenType::SEMICOLON: return "SEMICOLON";
        case TokenType::LEFT_PAREN: return "LEFT_PAREN";
        case TokenType::RIGHT_PAREN: return "RIGHT_PAREN";
        case TokenType::EOF_TOKEN: return "EOF";
        default: return "INVALID";
    }
}

} // namespace misql