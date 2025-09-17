#include "common/types.h"
#include <sstream>

namespace misql {

std::string Value::ToString() const {
    switch (type) {
        case DataType::INTEGER:
            return std::to_string(int_val);
        case DataType::BOOLEAN:
            return bool_val ? "true" : "false";
        case DataType::VARCHAR:
            return str_val;
        default:
            return "NULL";
    }
}

bool Value::operator==(const Value& other) const {
    if (type != other.type) return false;

    switch (type) {
        case DataType::INTEGER:
            return int_val == other.int_val;
        case DataType::BOOLEAN:
            return bool_val == other.bool_val;
        case DataType::VARCHAR:
            return str_val == other.str_val;
        default:
            return false;
    }
}

std::string Record::ToString() const {
    std::ostringstream oss;
    oss << "(";
    for (size_t i = 0; i < values.size(); ++i) {
        if (i > 0) oss << ", ";
        oss << values[i].ToString();
    }
    oss << ")";
    return oss.str();
}

} // namespace misql