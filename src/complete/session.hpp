// Everything that is offered for one word, from its first letter to its last.
// Sources answer at different times; rows() is always what is known now.
#pragma once

#include "complete/completer.hpp"
#include "complete/own_items.hpp"
#include "complete/ranking.hpp"

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace guoi::complete {

class Session : public std::enable_shared_from_this<Session> {
public:
    // `question.at` is the caret, `begin` where its word begins. `changed` runs
    // each time a source brought something new.
    Session(Question question, text::Position begin, std::vector<std::shared_ptr<Source>> sources, std::function<void()> changed);

    void ask();
    // The word as it is now. Nothing before its beginning may have changed.
    void typed(const text::Text& now, text::Position caret);

    [[nodiscard]] std::vector<Row> rows();
    [[nodiscard]] text::Position begin() const { return m_begin; }
    [[nodiscard]] text::Position caret() const { return m_caret; }
    [[nodiscard]] const std::string& word() const { return m_spot.word; }
    // The word as it is now also stands elsewhere in the open files. It is not
    // among the rows, because taking it would do nothing.
    [[nodiscard]] bool word_exists() const { return m_word_exists; }
    [[nodiscard]] bool by_sign() const { return m_by_sign; } // opened by a sign such as '.'
    [[nodiscard]] bool waiting() const; // a source has not answered yet
    // The one that is waited for takes long. What it told about fewer letters is
    // then no reason any more to put the words of the file behind the rest.
    void stop_waiting() { m_waited = true; }
    // The part of the text that taking this item replaces now.
    [[nodiscard]] text::Range replaced_by(const Item& item) const;

    // Has the source fill in what it left out, once per item. `known` runs when
    // it did, unless the rows are others by then.
    void ask_about(Candidate& candidate, std::function<void()> known);
    // The same for an item that is being taken: the answer comes in any case.
    void ask_late(const Candidate& candidate, std::function<void(Item)> answer) const;

private:
    struct Shelf {
        std::shared_ptr<Source> source;
        std::vector<Candidate> items;
        bool waiting = false;
        bool partial = false;
        std::string asked_with; // the word of the newest question...
        std::string told_for;   // ...and of the newest answer
        int turn = 0;           // answers to older questions are dropped
    };
    void ask(Shelf& shelf);
    [[nodiscard]] bool told_about_word(const Shelf& shelf) const;
    [[nodiscard]] int shelf_of(const Candidate& candidate) const; // -1 for our own items
    void take_answer(std::size_t index, int turn, Answer answer);
    void set_typed(std::vector<Candidate>& items) const;
    [[nodiscard]] std::string typed_for(const Item& item) const;

    Question m_question;
    bool m_by_sign = false;
    text::Position m_begin;
    text::Position m_caret;
    std::string m_before; // of the caret, on its line
    Spot m_spot;
    Nearby m_nearby;
    std::vector<Shelf> m_shelves;
    std::vector<Candidate> m_own;
    bool m_word_exists = false;
    bool m_waited = false; // long enough, for the word as it is now
    std::function<void()> m_changed;
};

} // namespace guoi::complete
