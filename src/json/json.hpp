// JSON for settings, language servers and data files. Objects keep the order
// they were written in, so saving somebody's settings does not shuffle them.
#pragma once

#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace guoi::json {

class Value;
using Array = std::vector<Value>;
using Member = std::pair<std::string, Value>;
using Object = std::vector<Member>;

class Value {
public:
    Value() = default; // null
    Value(std::nullptr_t) {}
    Value(bool value) : m_data(value) {}
    Value(int value) : m_data(static_cast<std::int64_t>(value)) {}
    Value(std::int64_t value) : m_data(value) {}
    Value(std::size_t value) : m_data(static_cast<std::int64_t>(value)) {}
    Value(double value) : m_data(value) {}
    Value(const char* value) : m_data(std::string(value)) {}
    Value(std::string_view value) : m_data(std::string(value)) {}
    Value(std::string value) : m_data(std::move(value)) {}
    Value(Array value) : m_data(std::move(value)) {}
    Value(Object value) : m_data(std::move(value)) {}

    [[nodiscard]] static Value object(std::initializer_list<Member> members) { return Value(Object(members)); }
    [[nodiscard]] static Value array(std::initializer_list<Value> items) { return Value(Array(items)); }

    [[nodiscard]] bool is_null() const { return std::holds_alternative<std::monostate>(m_data); }
    [[nodiscard]] bool is_bool() const { return std::holds_alternative<bool>(m_data); }
    [[nodiscard]] bool is_number() const;
    [[nodiscard]] bool is_string() const { return std::holds_alternative<std::string>(m_data); }
    [[nodiscard]] bool is_array() const { return std::holds_alternative<Array>(m_data); }
    [[nodiscard]] bool is_object() const { return std::holds_alternative<Object>(m_data); }

    // A value of another kind gives the fallback: data from outside never throws.
    [[nodiscard]] bool as_bool(bool fallback = false) const;
    [[nodiscard]] std::int64_t as_int(std::int64_t fallback = 0) const;
    [[nodiscard]] double as_number(double fallback = 0) const;
    [[nodiscard]] const std::string& as_string() const; // "" when it is no string
    [[nodiscard]] const Array& items() const;           // empty when it is no array
    [[nodiscard]] const Object& members() const;        // empty when it is no object

    // A missing member reads as null, so value["a"]["b"].as_int() is always safe.
    [[nodiscard]] const Value& operator[](std::string_view key) const;
    [[nodiscard]] const Value& operator[](const char* key) const { return (*this)[std::string_view(key)]; }
    [[nodiscard]] bool has(std::string_view key) const;

    // Both turn a null value into the right kind first.
    void set(std::string_view key, Value value);
    void push(Value value);

    friend bool operator==(const Value&, const Value&) = default;

private:
    std::variant<std::monostate, bool, std::int64_t, double, std::string, Array, Object> m_data;
};

struct ParseError {
    std::size_t at = 0;
    std::string reason;
};

// Accepts // comments and a comma before a closing bracket, which people write
// in settings files. Nothing on failure; `error` then says where and why.
[[nodiscard]] std::optional<Value> parse(std::string_view text, ParseError* error = nullptr);

// `indent` 0 writes one line.
[[nodiscard]] std::string dump(const Value& value, int indent = 0);

} // namespace guoi::json
