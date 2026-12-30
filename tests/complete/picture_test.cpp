// Pictures of the list, to look at. Skipped unless asked for by name:
//   guoi_complete_tests --no-skip -tc="picture*" ; they land in the current folder.
#include "complete/list_view.hpp"
#include "support/picture.hpp"

#include "look/tokens.hpp"

#include <doctest/doctest.h>

#include <string>
#include <vector>

using namespace guoi;
using namespace guoi::complete;

namespace {

Candidate offer(const std::string& label, const std::string& detail, ItemKind kind, const std::string& about = {}) {
    Candidate out;
    out.item.label = label;
    out.item.detail = detail;
    out.item.kind = kind;
    out.item.about = about;
    out.typed = "qu";
    return out;
}

std::vector<Candidate> bakery() {
    return {offer("quantity", "int", ItemKind::property, "How many of this item were ordered."),
            offer("queue_order", "(order) -> None", ItemKind::function),
            offer("QuoteStyle", "enum", ItemKind::type),
            offer("QUARTER", "int", ItemKind::constant),
            offer("quiet", "", ItemKind::keyword),
            offer("query", "snippet", ItemKind::snippet, "Ask the database"),
            offer("quite_a_long_name_for_a_function_that_is_cut", "dict[str, list[tuple[int, str]]]", ItemKind::method),
            offer("quota", "", ItemKind::word, "Word in prices.py"),
            offer("sequence", "module", ItemKind::module),
            offer("frequency", "float", ItemKind::variable)};
}

List list_of(std::vector<Candidate>& all, std::size_t count) {
    List out;
    for (std::size_t i = 0; i < count; ++i) out.rows.push_back({&all[i], 1, 0});
    out.width = list_width(out.rows);
    return out;
}

bamboo::Element placed(bamboo::Element card, float x, float y) {
    return bamboo::div().absolute().left(x).top(y).child(std::move(card));
}

} // namespace

TEST_CASE("picture: the list, short, long and empty" * doctest::skip()) {
    std::vector<Candidate> all = bakery();
    for (const look::Shade shade : {look::Shade::dark, look::Shade::light}) {
        look::choose(shade, look::Accent::green);
        List few = list_of(all, 4);
        List many = list_of(all, all.size());
        many.chosen = 2;
        List none;
        none.empty = "Nothing to suggest here";
        none.width = 200;
        const std::string name = shade == look::Shade::dark ? "list-dark.png" : "list-light.png";
        CHECK(test::save_picture(name, 900, 420, [&](bamboo::Ui& ui) {
            return bamboo::div().size_full().bg(look::tokens().slab).child(placed(draw_list(ui, few, {}), 30, 30))
                .child(placed(draw_list(ui, many, {}), 370, 30)).child(placed(draw_list(ui, none, {}), 30, 300));
        }));
    }
}
