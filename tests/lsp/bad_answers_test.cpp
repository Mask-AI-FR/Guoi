// Answers of language servers that make no sense. A server can be broken, and it
// repeats words of a project that somebody may have written to do harm.
#include "lsp/answers.hpp"
#include "lsp/suggestions.hpp"
#include "support/bad_bytes.hpp"
#include "syntax/language.hpp"

#include <doctest/doctest.h>

#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

using namespace guoi;

namespace {

const std::string kPath = "/nowhere/a.py";
const std::vector<std::string> kTexts = {"def total(orders):\n    return sum(orders)\n", "\xC3\xA9t\xC3\xA9 = \xF0\x9F\x98\x80 + 1\n\n\tx\n", "", "\n"};

std::string with_ranges(std::string words) { // RANGE stands for one
    const std::string range = R"j({"start":{"line":0,"character":4},"end":{"line":1,"character":2}})j";
    for (std::size_t at = words.find("RANGE"); at != std::string::npos; at = words.find("RANGE", at)) words.replace(at, 5, range);
    return words;
}

const std::vector<std::string>& good_answers() {
    static const std::vector<std::string> all = {
        with_ranges(R"j({"contents":{"kind":"markdown","value":"```python\ndef total(orders)\n```\nAdds."},"range":RANGE})j"),
        with_ranges(R"j({"contents":["words",{"language":"c","value":"int x"}]})j"),
        with_ranges(R"j({"signatures":[{"label":"total(orders, tax)","documentation":"Adds.","parameters":[{"label":[6,12]},{"label":"tax","documentation":{"kind":"plaintext","value":"*x*"}}]}],"activeSignature":0,"activeParameter":1})j"),
        with_ranges(R"j([{"range":RANGE,"severity":2,"code":12,"source":"x","message":"bad (fix available)","relatedInformation":[{"location":{"uri":"file:///nowhere/b.py","range":RANGE},"message":"here"}]}])j"),
        with_ranges(R"j([{"range":RANGE,"newText":"a\nb"},{"range":{"start":{"line":1,"character":2},"end":{"line":1,"character":9}},"newText":""}])j"),
        with_ranges(R"j([{"uri":"file:///nowhere/a.py","range":RANGE},{"targetUri":"file:///nowhere/b.py","targetRange":RANGE,"targetSelectionRange":RANGE}])j"),
        with_ranges(R"j({"changes":{"file:///nowhere/a.py":[{"range":RANGE,"newText":"x"}]}})j"),
        with_ranges(R"j({"documentChanges":[{"textDocument":{"uri":"file:///nowhere/a.py","version":3},"edits":[{"range":RANGE,"newText":"x"}]}]})j"),
        with_ranges(R"j({"isIncomplete":true,"itemDefaults":{"editRange":RANGE,"insertTextFormat":2},"items":[{"label":"total","kind":3,"detail":"(orders) -> int","insertText":"total(${1:orders})","insertTextFormat":2,"sortText":"a","filterText":"total","textEdit":{"range":RANGE,"newText":"total"},"additionalTextEdits":[{"range":RANGE,"newText":"import x\n"}],"tags":[1],"preselect":true,"labelDetails":{"detail":"x","description":"y"},"documentation":{"kind":"markdown","value":"*b*"}},{"label":"b","textEdit":{"insert":RANGE,"replace":RANGE,"newText":"b"}}]})j")};
    return all;
}

json::Value something(test::Chance& chance) {
    static const std::vector<json::Value> all = {
        nullptr, true, -1, 0, 7, std::int64_t{2147483648}, std::int64_t{9223372036854775807}, 1e300, 0.5, "", "a\n${1:b", "\xF0\x9F\x98\x80", "\xFF\xC3", "file:///nowhere/a.py",
        json::Value::array({}), json::Value::array({3, 1}), json::Value::object({}), json::Value::object({{"line", -5}, {"character", 1 << 30}}), *json::parse(with_ranges("RANGE"))};
    return all[chance() % all.size()];
}

// Another value somewhere inside, so that it stays good JSON.
json::Value with_something_else(const json::Value& value, test::Chance& chance) {
    const std::size_t size = value.items().size() + value.members().size();
    if (size == 0 || chance() % 5 == 0) return something(chance);
    if (value.is_array()) {
        json::Array items = value.items();
        json::Value& one = items[chance() % size];
        one = with_something_else(one, chance);
        return items;
    }
    json::Object members = value.members();
    json::Value& one = members[chance() % size].second;
    one = with_something_else(one, chance);
    return members;
}

// In order and inside the text. A server that counts in bytes may name the middle
// of a letter; the text takes that as its start, so no edit cuts it in two.
void check(const text::Text& text, const text::Range& range) {
    CHECK(range.start <= range.end);
    for (const text::Position& at : {range.start, range.end}) {
        REQUIRE((at.line >= 0 && at.line < text.line_count()));
        REQUIRE((at.column >= 0 && at.column <= static_cast<int>(text.line(at.line).size())));
        const std::size_t place = text.offset(at);
        const std::string next = text.slice(place, place + 1);
        CHECK((next.empty() || (static_cast<unsigned char>(next.front()) & 0xC0) != 0x80));
    }
}

void check_help(const json::Value& value, lsp::Places& places) {
    if (const auto hover = lsp::read_hover(value, places); hover && hover->range) check(places.text(), *hover->range);
    if (const auto signature = lsp::read_signature(value)) CHECK((signature->from >= 0 && signature->from <= signature->to && signature->to <= static_cast<int>(signature->label.size())));
    for (const editor::Mark& mark : lsp::read_marks(value, places, kPath)) check(places.text(), mark.range);
}

void check_edits(const json::Value& value, lsp::Places& places) {
    text::Position last;
    for (const auto& [range, words] : lsp::read_edits(value, places)) {
        check(places.text(), range);
        CHECK(range.start >= last); // two never speak about the same words
        last = range.end;
    }
    lsp::Library library({{kPath, places.text()}});
    for (const lsp::Place& place : lsp::read_places(value, library, places.units())) check(library.text(place.path), place.range);
    const auto files = lsp::read_file_edits(value, library, places.units());
    if (!files) return;
    for (const lsp::FileEdit& file : *files) {
        for (const auto& edit : file.edits) check(library.text(file.path), edit.first);
    }
}

void check_suggestions(const json::Value& value, lsp::Places& places) {
    const syntax::Language& language = syntax::language_by_id("python");
    const complete::Answer answer = lsp::read_suggestions(std::make_shared<const json::Value>(value), places, language);
    for (const complete::Item& one : answer.items) {
        const complete::Item item = lsp::with_details(one, value, places, language);
        if (item.replaces) check(places.text(), *item.replaces);
        for (const auto& also : item.also) check(places.text(), also.first);
    }
}

} // namespace

TEST_CASE("no answer of a server points outside the text, whatever it says") {
    const test::BadBytes from{.examples = good_answers(), .pieces = {"null", "-1", "[]", "{}", "\"\"", "\"range\":", "\"line\":", "2147483648", "1e300", ","}, .rounds = 4000};
    test::with_bad_bytes(from, [](std::string_view bytes, test::Chance& chance) {
        std::optional<json::Value> value = json::parse(bytes);
        if (!value) value = json::parse(good_answers()[chance() % good_answers().size()]);
        REQUIRE(value);
        for (auto times = chance() % 4; times > 0; --times) value = with_something_else(*value, chance);
        lsp::Places places(text::Text(kTexts[chance() % kTexts.size()]), chance() % 2 == 0 ? lsp::Units::utf16 : lsp::Units::bytes);
        check_help(*value, places);
        check_edits(*value, places);
        check_suggestions(*value, places);
    });
}
