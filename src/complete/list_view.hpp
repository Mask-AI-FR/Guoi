// The list of suggestions as it is drawn. It decides nothing.
#pragma once

#include "complete/ranking.hpp"

#include <bamboo/core/app.hpp>

#include <functional>
#include <string>
#include <vector>

namespace guoi::complete {

struct List {
    std::vector<Row> rows;
    int chosen = 0;
    int first = 0;        // the first row that was seen at the last drawing
    float width = 0;
    bool reveal = false;  // bring the chosen row into view at the next drawing
    std::string empty;    // said instead of rows when there are none
};

// How far the text of a row is from the left edge of the list: the list is put
// so that its words stand right under the word being typed.
inline constexpr float kListInset = 15;

[[nodiscard]] float list_width(const std::vector<Row>& rows);
[[nodiscard]] float list_height(const List& list);
[[nodiscard]] bamboo::Element draw_list(bamboo::Ui& ui, List& list, const std::function<void(int)>& take);

// The first sentence of a help text, without its Markdown signs.
[[nodiscard]] std::string first_line(std::string_view markdown);

} // namespace guoi::complete
