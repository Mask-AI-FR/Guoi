// Opens one part of the app alone in a real window, to try it with the hands or
// with a script. Used by tests/<module>/trial.cpp.
#pragma once

#include "keys/keys.hpp"

#include <bamboo/core/app.hpp>

#include <functional>
#include <vector>

namespace guoi::test {

struct Trial {
    std::function<bamboo::Element(bamboo::Ui&)> build;
    std::function<std::vector<keys::Command>()> commands; // their shortcuts work
    std::function<keys::Holder()> holder;                 // empty = always the code
};

int run_trial(Trial trial);

} // namespace guoi::test
