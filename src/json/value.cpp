#include "json/json.hpp"

#include <cmath>
#include <limits>

namespace guoi::json {

namespace {

const Value kNull;
const std::string kNoText;
const Array kNoItems;
const Object kNoMembers;

} // namespace

bool Value::is_number() const {
    return std::holds_alternative<std::int64_t>(m_data) || std::holds_alternative<double>(m_data);
}

bool Value::as_bool(bool fallback) const {
    const bool* value = std::get_if<bool>(&m_data);
    return value ? *value : fallback;
}

std::int64_t Value::as_int(std::int64_t fallback) const {
    if (const auto* value = std::get_if<std::int64_t>(&m_data)) return *value;
    const double* value = std::get_if<double>(&m_data);
    constexpr double kLimit = 9007199254740992.0; // whole numbers are exact below 2^53
    if (!value || !std::isfinite(*value) || std::abs(*value) > kLimit) return fallback;
    return static_cast<std::int64_t>(*value);
}

double Value::as_number(double fallback) const {
    if (const auto* value = std::get_if<std::int64_t>(&m_data)) return static_cast<double>(*value);
    const double* value = std::get_if<double>(&m_data);
    return value ? *value : fallback;
}

const std::string& Value::as_string() const {
    const std::string* value = std::get_if<std::string>(&m_data);
    return value ? *value : kNoText;
}

const Array& Value::items() const {
    const Array* value = std::get_if<Array>(&m_data);
    return value ? *value : kNoItems;
}

const Object& Value::members() const {
    const Object* value = std::get_if<Object>(&m_data);
    return value ? *value : kNoMembers;
}

const Value& Value::operator[](std::string_view key) const {
    for (const Member& member : members()) {
        if (member.first == key) return member.second;
    }
    return kNull;
}

bool Value::has(std::string_view key) const {
    for (const Member& member : members()) {
        if (member.first == key) return true;
    }
    return false;
}

void Value::set(std::string_view key, Value value) {
    if (!is_object()) m_data = Object{};
    auto& object = std::get<Object>(m_data);
    for (Member& member : object) {
        if (member.first == key) {
            member.second = std::move(value);
            return;
        }
    }
    object.emplace_back(std::string(key), std::move(value));
}

void Value::push(Value value) {
    if (!is_array()) m_data = Array{};
    std::get<Array>(m_data).push_back(std::move(value));
}

} // namespace guoi::json
