#include "terminal/terminals.hpp"

#include "look/widgets.hpp"

namespace guoi::terminal {

struct Terminals::State {};
Terminals::Terminals(std::string, Hooks) {}
Terminals::~Terminals() = default;
bamboo::Element Terminals::build(bamboo::Ui&) { return look::label("Terminal", look::tokens().soft); }
void Terminals::set_font_size(float) {}
void Terminals::focus() {}
bool Terminals::focused() const { return false; }
void Terminals::add(const std::string&) {}
void Terminals::run(const std::string&, const std::string&) {}
void Terminals::stop(const std::string&) {}
bool Terminals::running(const std::string&) const { return false; }
std::vector<std::string> Terminals::busy() const { return {}; }

} // namespace guoi::terminal
