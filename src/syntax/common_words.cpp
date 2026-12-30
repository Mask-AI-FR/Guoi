#include "syntax/common_words.hpp"

#include "syntax/language.hpp"

#include <algorithm>
#include <array>
#include <string>

namespace guoi::syntax {

namespace {

// As in the languages with a parser: these are values, and "this" is too often
// there to have a colour.
constexpr auto kConstants = std::to_array<std::string_view>({"false", "inf", "na", "nan", "nil", "none", "nothing", "null", "nullptr", "true", "undefined"});
constexpr auto kPlainWords = std::to_array<std::string_view>({"base", "me", "self", "super", "this"});
constexpr auto kBasicTypes = std::to_array<std::string_view>(
    {"bit", "bit_vector", "bits", "bool", "boolean", "byte", "bytes", "char", "character", "complex", "cstring", "dag", "date",
     "decimal", "double", "f16", "f32", "f64", "felt252", "float", "float32", "float64", "hex", "i1", "i128", "i16", "i32", "i64", "i8",
     "int", "int16", "int32", "int64", "int8", "integer", "io", "logic", "logical", "long", "longint", "memref", "nat", "natural", "number",
     "positive", "ptr", "real", "reg", "sbyte", "short", "shortint", "signed", "size_t", "std_logic", "std_logic_vector", "string", "tensor", "text",
     "tristate", "u128", "u16", "u256", "u32", "u64", "u8", "ubyte", "uint", "uint16", "uint32", "uint64", "uint8", "ulong", "unsigned",
     "ushort", "vector", "void", "wire"});
// In settings. In other languages "on" is a word like "for".
constexpr auto kSwitches = std::to_array<std::string_view>({"no", "off", "on", "yes"});

} // namespace

Kind kind_of_keyword(std::string_view keyword, bool is_setting) {
    const std::string word = lower_case(keyword.starts_with('#') ? keyword.substr(1) : keyword); // "#true" of KDL
    const auto is_one_of = [&](const auto& words) { return std::ranges::find(words, word) != words.end(); };
    if (is_one_of(kConstants) || (is_setting && is_one_of(kSwitches))) return Kind::constant;
    if (is_one_of(kBasicTypes)) return Kind::type;
    return is_one_of(kPlainWords) ? Kind::plain : Kind::keyword;
}

bool is_basic_type(std::string_view word) { return std::ranges::find(kBasicTypes, lower_case(word)) != kBasicTypes.end(); }

} // namespace guoi::syntax
