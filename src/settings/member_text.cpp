#include "settings/member_text.hpp"

#include <algorithm>
#include <optional>

namespace guoi::settings {

namespace {

constexpr std::size_t kNone = std::string_view::npos;
constexpr int kIndent = 2;

struct Member {
    std::string name;
    std::size_t start = 0; // of the name
    std::size_t value = 0;
    std::size_t end = 0;   // after the value
    std::size_t comma = kNone;
};

struct Object {
    std::size_t open = 0;
    std::size_t close = 0;
    std::vector<Member> members;
};

// The place after "*/". The star of "/*" is not the one that ends it.
std::size_t end_of_comment(std::string_view text, std::size_t begin) {
    const std::size_t end = text.find("*/", begin + 2);
    return end == kNone ? text.size() : end + 2;
}

// Where the line with this place ends. A comment that begins on it and ends on
// another one belongs to it.
std::size_t end_of_line(std::string_view text, std::size_t at) {
    while (at < text.size() && text[at] != '\n') {
        if (text.substr(at).starts_with("//")) return text.find('\n', at);
        at = text.substr(at).starts_with("/*") ? end_of_comment(text, at) : at + 1;
    }
    return at < text.size() ? at : kNone;
}

// Walks over text that json::parse() has accepted, so it never meets nonsense.
class Walk {
public:
    Walk(std::string_view text, std::size_t at) : m_text(text), m_at(at) {}

    [[nodiscard]] Object object() {
        Object out;
        skip_space();
        out.open = m_at++;
        for (skip_space(); sign() != '}' && sign() != 0; skip_space()) out.members.push_back(member());
        out.close = m_at;
        return out;
    }

private:
    [[nodiscard]] char sign() const { return m_at < m_text.size() ? m_text[m_at] : '\0'; }

    Member member() {
        Member out;
        out.start = m_at;
        skip_string();
        if (const auto name = json::parse(m_text.substr(out.start, m_at - out.start))) out.name = name->as_string();
        skip_space();
        ++m_at; // the colon
        skip_space();
        out.value = m_at;
        skip_value();
        out.end = m_at;
        skip_space();
        if (sign() == ',') out.comma = m_at++;
        return out;
    }

    // Blanks and comments.
    void skip_space() {
        while (m_at < m_text.size()) {
            if (m_text.substr(m_at).starts_with("//")) m_at = std::min(m_text.find('\n', m_at), m_text.size());
            else if (m_text.substr(m_at).starts_with("/*")) m_at = end_of_comment(m_text, m_at);
            else if (std::string_view(" \t\r\n").find(m_text[m_at]) != kNone) ++m_at;
            else return;
        }
    }

    void skip_string() {
        for (++m_at; m_at < m_text.size() && m_text[m_at] != '"'; ++m_at) {
            if (m_text[m_at] == '\\') ++m_at;
        }
        ++m_at;
    }

    void skip_value() {
        if (sign() == '"') return skip_string();
        if (sign() != '{' && sign() != '[') {
            m_at = std::min(m_text.find_first_of(",}] \t\r\n/", m_at), m_text.size());
            return;
        }
        int depth = 0;
        do {
            skip_space();
            if (sign() == '"') {
                skip_string();
                continue;
            }
            if (sign() == '{' || sign() == '[') ++depth;
            if (sign() == '}' || sign() == ']') --depth;
            ++m_at;
        } while (depth > 0 && m_at < m_text.size());
    }

    std::string_view m_text;
    std::size_t m_at = 0;
};

std::size_t line_start(std::string_view text, std::size_t at) {
    const std::size_t before = at == 0 ? kNone : text.rfind('\n', at - 1);
    return before == kNone ? 0 : before + 1;
}

std::string blanks_before(std::string_view text, std::size_t at) {
    const std::size_t start = line_start(text, at);
    const std::size_t end = std::min(text.find_first_not_of(" \t", start), at);
    return std::string(text.substr(start, end - start));
}

// The value as text, its inner lines moved in as far as the line it stands on.
std::string written(const json::Value& value, const std::string& indent) {
    std::string out = json::dump(value, kIndent);
    for (std::size_t at = out.find('\n'); at != kNone; at = out.find('\n', at + 1)) out.insert(at + 1, indent);
    return out;
}

void add_member(std::string& text, const Object& object, const std::string& name, const json::Value& value) {
    const std::string outside = blanks_before(text, object.open);
    const bool first = object.members.empty();
    const std::string inside = first ? outside + std::string(kIndent, ' ') : blanks_before(text, object.members.back().start);
    const std::string line = "\n" + inside + json::dump(json::Value(name)) + ": " + written(value, inside);
    const std::string_view room = std::string_view(text).substr(object.open + 1, object.close - object.open - 1);
    if (first) {
        // Keeps a comment that is alone in there.
        const bool blank = room.find_first_not_of(" \t\r\n") == kNone;
        const std::size_t after = blank ? object.open + 1 : text.find_last_not_of(" \t\r\n", object.close - 1) + 1;
        text.replace(after, object.close - after, line + "\n" + outside);
        return;
    }
    const Member& last = object.members.back();
    // A comment behind the last value stays on its line.
    const std::size_t end = end_of_line(text, last.end);
    const bool own_line = end != kNone && end < object.close;
    // From the back to the front, so the places stay right.
    if (!own_line) text.insert(object.close, "\n" + outside);
    text.insert(own_line ? end : (last.comma == kNone ? last.end : last.comma + 1), line);
    if (last.comma == kNone) text.insert(last.end, ",");
}

const Member* named(const Object& object, const std::string& name) {
    const auto found = std::ranges::find(object.members, name, &Member::name);
    return found == object.members.end() ? nullptr : &*found;
}

// The object that holds the last name of the way; nothing when it is missing.
std::optional<Object> holder(const std::string& text, const Way& way) {
    std::size_t at = 0;
    for (std::size_t step = 0; step + 1 < way.size(); ++step) {
        const Object object = Walk(text, at).object();
        const Member* next = named(object, way[step]);
        if (!next || text[next->value] != '{') return std::nullopt;
        at = next->value;
    }
    return Walk(text, at).object();
}

} // namespace

std::string with_value(std::string text, const Way& way, const json::Value& value) {
    const std::optional<Object> object = holder(text, way);
    if (!object) {
        // Something of the way is missing: write it as one value a step higher.
        const Way above(way.begin(), way.end() - 1);
        return with_value(std::move(text), above, json::Value::object({{way.back(), value}}));
    }
    if (const Member* member = named(*object, way.back())) {
        text.replace(member->value, member->end - member->value, written(value, blanks_before(text, member->start)));
    } else {
        add_member(text, *object, way.back(), value);
    }
    return text;
}

std::string without_value(std::string text, const Way& way) {
    const std::optional<Object> object = holder(text, way);
    const Member* member = object ? named(*object, way.back()) : nullptr;
    if (!member) return text;
    std::size_t from = member->start;
    std::size_t to = member->comma == kNone ? member->end : member->comma + 1;
    // The whole line goes when nothing else is on it.
    const std::size_t start = line_start(text, from);
    const std::size_t after = text.find_first_not_of(" \t\r", to);
    const bool alone = text.find_first_not_of(" \t", start) == from && after != kNone && text[after] == '\n';
    if (alone && start > 0) {
        from = start - 1;
        to = after;
    }
    // The one before it is the last now: its comma goes too.
    const bool last = member == &object->members.back();
    text.erase(from, to - from);
    if (last && object->members.size() > 1) {
        const Member& before = *(member - 1);
        if (before.comma != kNone && member->comma == kNone) text.erase(before.comma, 1);
    }
    return text;
}

} // namespace guoi::settings
