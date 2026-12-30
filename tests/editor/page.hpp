// A view with what the window gives it: shortcuts, tips and messages. For tests
// that go from the code to a field or a button and back.
#pragma once

#include "editor/view.hpp"
#include "support/stage.hpp"

#include <string>

namespace guoi::test {

class Page {
public:
    explicit Page(const std::string& text, const std::string& file = "notes.txt");

    // One of the view's commands, by its id without "editor.".
    void run(std::string_view command);
    // The text with the selection in it: "one «two»".
    [[nodiscard]] std::string shows() const;
    [[nodiscard]] std::string text() const { return document.text().str(); }
    // How many boxes of this colour are behind the letters.
    [[nodiscard]] static int boxes(bamboo::Color colour);
    // Waits for the helper threads, then draws again.
    void settle();

    editor::Document document;
    syntax::Syntax syntax;
    editor::View view;

private:
    bamboo::Element build(bamboo::Ui& ui);
    bool m_connected = false;

public:
    Stage stage; // last: it draws the others
};

} // namespace guoi::test
