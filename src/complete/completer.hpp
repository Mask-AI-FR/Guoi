// Suggestions while typing. Words, keywords and snippets come from here; a
// language server adds its own through Source.
#pragma once

#include "editor/view.hpp"
#include "syntax/language.hpp"
#include "text/text.hpp"

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace guoi::complete {

enum class ItemKind : std::uint8_t { word, keyword, snippet, function, method, type, variable, property, constant, module, file, other };

struct Item {
    std::string label;  // what the list shows
    std::string detail; // on the right: a type, a place
    std::string about;  // help text, may be long
    std::string signature; // all of its type on one line, said when there is no help text
    std::string insert; // empty = the label
    bool snippet = false;
    ItemKind kind = ItemKind::other;
    std::string filter; // compared with what was typed; empty = the label
    std::string order;  // the source's own order; empty = the label
    std::optional<text::Range> replaces; // empty = the word being typed
    std::vector<std::pair<text::Range, std::string>> also; // such as a new import
    bool preferred = false; // what the place asks for, such as the right type
    bool outdated = false;  // still there, but should not be used any more
    bool again = false;     // there is more to choose right after it, as in "color: "
    std::shared_ptr<const void> origin; // the source's own note, handed back in complete_item()
};

struct Question {
    std::string path;
    const syntax::Language* language = nullptr;
    text::Text text;
    text::Position at;
    std::string word;   // the part of a word before the caret
    char trigger = 0;   // the sign that asked, such as '.'; 0 for a word or Ctrl+Space
};

struct Answer {
    std::vector<Item> items;
    bool partial = false; // there are more: ask again when another letter is typed
};

class Source {
public:
    virtual ~Source() = default;
    // Answers on the window thread, once, now or later. Late answers are ignored.
    virtual void ask(const Question& question, std::function<void(Answer)> answer) = 0;
    // Fills in `about` and `also` of the chosen item when they were left out.
    virtual void complete_item(const Item& item, std::function<void(Item)> answer) { answer(item); }
    // Signs that open the list by themselves in this language, such as '.'.
    [[nodiscard]] virtual std::string triggers(const syntax::Language&) const { return {}; }
};

// Shows the list for one open file. Attach it before the view is first drawn.
class Completer {
public:
    Completer(editor::View& view, editor::Document& document, const syntax::Language& language, std::string path);
    ~Completer();
    Completer(const Completer&) = delete;
    Completer& operator=(const Completer&) = delete;

    void add(std::shared_ptr<Source> source);
    void set_path(std::string path);
    void set_automatic(bool on); // off: only Ctrl+Space opens the list
    void open();                 // Ctrl+Space
    void close();
    [[nodiscard]] bool is_open() const;
    // "Show suggestions" (Ctrl+Space), for the menu and "find a command".
    [[nodiscard]] std::vector<keys::Command> commands();

    // To be called from the hooks with the same names in View.
    bool before_key(int key, int mods);
    void on_typed(std::string_view typed);
    void on_moved();

private:
    struct State;
    std::shared_ptr<State> m_state;
};

// Words of every open file, offered in all of them.
void remember_words(const std::string& path, const text::Text& text);
void forget_words(const std::string& path);

// How well `typed` fits `candidate`: 0 = not at all. `places`, when given,
// receives the bytes that matched, to show them brighter.
[[nodiscard]] int fit(std::string_view typed, std::string_view candidate, std::vector<int>* places = nullptr);

} // namespace guoi::complete
