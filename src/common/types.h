#pragma once

#include <string>
#include <vector>
#include <memory>
#include <unordered_map>
#include <cstdint>

namespace misql {

// 基础类型定义
using PageId = uint32_t;
using SlotId = uint16_t;
using RowId = uint64_t;

constexpr PageId INVALID_PAGE_ID = static_cast<PageId>(-1);
constexpr SlotId INVALID_SLOT_ID = static_cast<SlotId>(-1);
constexpr size_t PAGE_SIZE = 4096;

// SQL数据类型
enum class DataType {
    INTEGER,
    VARCHAR,
    BOOLEAN,
    INVALID
};

// 值类型
class Value {
public:
    DataType type;
    union {
        int32_t int_val;
        bool bool_val;
    };
    std::string str_val;

    Value() : type(DataType::INVALID) {}
    explicit Value(int32_t val) : type(DataType::INTEGER), int_val(val) {}
    explicit Value(bool val) : type(DataType::BOOLEAN), bool_val(val) {}
    explicit Value(const std::string& val) : type(DataType::VARCHAR), str_val(val) {}

    std::string ToString() const;
    bool operator==(const Value& other) const;
};

// 列定义
struct ColumnDef {
    std::string name;
    DataType type;
    size_t max_length = 0; // VARCHAR类型使用

    ColumnDef(const std::string& n, DataType t, size_t len = 0)
        : name(n), type(t), max_length(len) {}
};

// 记录结构
struct Record {
    std::vector<Value> values;

    Record() = default;
    explicit Record(const std::vector<Value>& vals) : values(vals) {}

    std::string ToString() const;
};

// 错误类型
enum class ErrorType {
    LEXICAL_ERROR,
    SYNTAX_ERROR,
    SEMANTIC_ERROR,
    EXECUTION_ERROR
};

struct Error {
    ErrorType type;
    size_t line;
    size_t column;
    std::string message;

    Error(ErrorType t, size_t l, size_t c, const std::string& msg)
        : type(t), line(l), column(c), message(msg) {}
};

} // namespace misql