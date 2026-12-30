// A list with any number of rows of the same height. Only the rows on screen,
// and a few around them, are built.
#pragma once

#include "look/tokens.hpp"

#include <bamboo/core/app.hpp>

#include <cstddef>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <utility>

namespace guoi::project {

class LongList {
public:
    // `key` names the place where the scrolling is remembered.
    explicit LongList(std::string key, float row = look::kRow) : m_key(std::move(key)), m_row(row) {}

    using MakeRow = std::function<bamboo::Element(std::size_t number)>;
    // The caller may still add what the list itself should do, such as keys.
    [[nodiscard]] bamboo::Element build(bamboo::Ui& ui, std::size_t count, const MakeRow& make_row);

    // Scrolls as little as needed until a row can be seen.
    void reveal(bamboo::Ui& ui, std::size_t number, std::size_t count) const;
    // Moves everything by some rows, so that what somebody looks at stays where
    // it is when rows come or go above it.
    void shift(bamboo::Ui& ui, std::ptrdiff_t rows) const;
    // The first row that can be seen completely.
    [[nodiscard]] std::size_t first_seen(bamboo::Ui& ui) const;
    [[nodiscard]] std::size_t rows_per_page() const;

    // Where the list is in the window, and where one of its rows is.
    [[nodiscard]] const bamboo::Rect& box() const { return *m_box; }
    [[nodiscard]] float top_of(bamboo::Ui& ui, std::size_t number) const;
    // The row at a place in the window, which may come after the last one. None
    // outside the list.
    [[nodiscard]] std::optional<std::size_t> number_at(bamboo::Ui& ui, float x, float y) const;

private:
    std::string m_key;
    float m_row;
    // The last layout may still tell its size when the list is gone.
    std::shared_ptr<bamboo::Rect> m_box = std::make_shared<bamboo::Rect>();
};

} // namespace guoi::project
