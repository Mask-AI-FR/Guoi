#include "syntax/grammar.hpp"

#include "platform/files.hpp"
#include "syntax/query_source.hpp"

#include <dlfcn.h>

#include <algorithm>
#include <filesystem>
#include <map>
#include <mutex>

namespace guoi::syntax {

namespace {

namespace fs = std::filesystem;

// The names come from our own list, but they become a path to a library that
// runs inside the app: anything but a plain word is refused.
bool plain_name(std::string_view name) {
    return !name.empty() && std::ranges::all_of(name, [](char c) {
        return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_';
    });
}

const TSLanguage* load_parser(const std::string& name) {
    const fs::path file = platform::resource_folder() / "parsers" / name / (name + ".so");
    // Never closed: trees and files that are still open point into it.
    void* library = dlopen(file.c_str(), RTLD_NOW | RTLD_LOCAL);
    if (!library) return nullptr;
    void* const symbol = dlsym(library, ("tree_sitter_" + name).c_str());
    if (!symbol) return nullptr;
    const TSLanguage* language = reinterpret_cast<const TSLanguage* (*)()>(symbol)();
    const std::uint32_t version = language ? ts_language_abi_version(language) : 0;
    const bool fits = version >= TREE_SITTER_MIN_COMPATIBLE_LANGUAGE_VERSION && version <= TREE_SITTER_LANGUAGE_VERSION;
    return fits ? language : nullptr;
}

// Signs that only separate are quiet in every language, also where the parser's
// own questions forget them. These come first, so anything else wins.
std::string quiet_signs(const TSLanguage* language) {
    std::string out;
    const auto add = [&](std::string_view sign, std::string_view name) {
        const auto size = static_cast<std::uint32_t>(sign.size());
        if (ts_language_symbol_for_name(language, sign.data(), size, false) == 0) return;
        out.append("\"").append(sign).append("\" @").append(name).append("\n");
    };
    for (const std::string_view sign : {"(", ")", "[", "]", "{", "}", ",", ";"}) add(sign, "punctuation");
    // These also stand inside of names, which keep their colour.
    for (const std::string_view sign : {".", ":", "::"}) add(sign, "punctuation.weak");
    return out;
}

// Sentences with a few signs in between.
bool prose(std::string_view name) { return name.starts_with("markdown") || name.starts_with("asciidoc") || name == "latex" || name == "rst"; }

// A file that is not there reads as empty: no parser has all of them.
std::string read(const fs::path& path) {
    auto file = platform::read_file(path);
    return file ? std::move(*file) + "\n" : std::string();
}

// Our corrections. A first line such as "; inherits: c, cpp" puts those of
// other parsers before them.
std::string read_ours(const std::string& name, int depth = 0) {
    constexpr std::string_view kInherits = "; inherits:";
    constexpr int kDeepest = 3; // two files that name each other must not hang the app
    const std::string own = read(platform::resource_folder() / "languages" / "queries" / (name + ".scm"));
    if (!own.starts_with(kInherits) || depth == kDeepest) return own;
    std::string out;
    std::string_view others = std::string_view(own).substr(0, own.find('\n')).substr(kInherits.size());
    while (!others.empty()) {
        const std::size_t end = std::min(others.find(','), others.size());
        std::string_view other = others.substr(0, end);
        other.remove_prefix(std::min(other.find_first_not_of(' '), other.size()));
        if (plain_name(other)) out += read_ours(std::string(other), depth + 1);
        others.remove_prefix(std::min(end + 1, others.size()));
    }
    return out + own;
}

// One file of ours holds all sorts of questions; the names in them say which.
struct Ours {
    std::string colours;
    std::string embedded;
    std::string whole;
    std::string symbols;
};

Ours sorted(const std::string& source) {
    Ours out;
    for (const auto& [from, to] : patterns_of(source)) {
        const std::string pattern = source.substr(from, to - from) + "\n";
        const auto has = [&](std::string_view word) { return pattern.find(word) != std::string::npos; };
        if (has("injection.page")) out.whole += pattern;
        else if (has("@injection.")) out.embedded += pattern;
        else if (has("@symbol.")) out.symbols += pattern;
        else out.colours += pattern;
    }
    return out;
}

std::shared_ptr<const Grammar> load(const std::string& name) {
    if (!plain_name(name)) return nullptr;
    const TSLanguage* language = load_parser(name);
    if (!language) return nullptr;
    auto out = std::make_shared<Grammar>();
    out->name = name;
    out->language = language;
    out->is_prose = prose(name);
    const fs::path folder = platform::resource_folder() / "parsers" / name;
    const Ours ours = sorted(read_ours(name));
    const std::string signs = out->is_prose ? std::string() : quiet_signs(language);
    out->colours = Query(language, signs + read(folder / "highlights.scm"), ours.colours);
    out->embedded = Query(language, read(folder / "injections.scm"), ours.embedded);
    out->whole = Query(language, {}, ours.whole);
    out->symbol_questions = ours.symbols;
    for (const std::string& capture : out->colours.names()) out->paints.push_back(paint_for(capture));
    return out;
}

struct Loaded {
    std::once_flag once;
    std::shared_ptr<const Grammar> grammar;
};

} // namespace

const Query& Grammar::symbols() const {
    std::call_once(m_symbols_made, [this] { m_symbols = Query(language, {}, symbol_questions); });
    return m_symbols;
}

std::shared_ptr<const Grammar> grammar(const std::string& parser) {
    static std::mutex mutex;
    // Never destroyed: a helper thread may still load one while the app closes.
    static auto* const all = new std::map<std::string, Loaded>;
    Loaded* loaded = nullptr;
    {
        const std::lock_guard lock(mutex);
        loaded = &(*all)[parser];
    }
    std::call_once(loaded->once, [&] { loaded->grammar = load(parser); });
    return loaded->grammar;
}

} // namespace guoi::syntax
