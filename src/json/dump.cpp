#include "json/json.hpp"

#include <charconv>
#include <cmath>
#include <iterator>

namespace guoi::json {

namespace {

void put_string(std::string& out, std::string_view text) {
    constexpr std::string_view kDigits = "0123456789abcdef";
    out.push_back('"');
    for (const char c : text) {
        switch (c) {
        case '"': out += "\\\""; break;
        case '\\': out += "\\\\"; break;
        case '\n': out += "\\n"; break;
        case '\r': out += "\\r"; break;
        case '\t': out += "\\t"; break;
        default:
            if (static_cast<unsigned char>(c) < 0x20) {
                out += "\\u00";
                out.push_back(kDigits[static_cast<unsigned char>(c) >> 4]);
                out.push_back(kDigits[static_cast<unsigned char>(c) & 0xF]);
            } else {
                out.push_back(c);
            }
        }
    }
    out.push_back('"');
}

void put_number(std::string& out, const Value& value) {
    char buffer[40];
    const double number = value.as_number();
    const std::int64_t whole = value.as_int();
    const bool is_whole = number == static_cast<double>(whole);
    // JSON has no way to write these two.
    if (!std::isfinite(number)) {
        out += "null";
        return;
    }
    const auto end = is_whole ? std::to_chars(std::begin(buffer), std::end(buffer), whole)
                              : std::to_chars(std::begin(buffer), std::end(buffer), number);
    out.append(buffer, end.ptr);
}

void new_line(std::string& out, int indent, int depth) {
    if (indent <= 0) return;
    out.push_back('\n');
    out.append(static_cast<std::size_t>(indent * depth), ' ');
}

void put(std::string& out, const Value& value, int indent, int depth);

void put_items(std::string& out, const Value& list, int indent, int depth) {
    out.push_back('[');
    bool first = true;
    for (const Value& item : list.items()) {
        if (!first) out.push_back(',');
        first = false;
        new_line(out, indent, depth + 1);
        put(out, item, indent, depth + 1);
    }
    if (!first) new_line(out, indent, depth);
    out.push_back(']');
}

void put_members(std::string& out, const Value& object, int indent, int depth) {
    out.push_back('{');
    bool first = true;
    for (const Member& member : object.members()) {
        if (!first) out.push_back(',');
        first = false;
        new_line(out, indent, depth + 1);
        put_string(out, member.first);
        out += indent > 0 ? ": " : ":";
        put(out, member.second, indent, depth + 1);
    }
    if (!first) new_line(out, indent, depth);
    out.push_back('}');
}

void put(std::string& out, const Value& value, int indent, int depth) {
    if (value.is_null()) {
        out += "null";
    } else if (value.is_bool()) {
        out += value.as_bool() ? "true" : "false";
    } else if (value.is_number()) {
        put_number(out, value);
    } else if (value.is_string()) {
        put_string(out, value.as_string());
    } else if (value.is_array()) {
        put_items(out, value, indent, depth);
    } else {
        put_members(out, value, indent, depth);
    }
}

} // namespace

std::string dump(const Value& value, int indent) {
    std::string out;
    put(out, value, indent, 0);
    return out;
}

} // namespace guoi::json
