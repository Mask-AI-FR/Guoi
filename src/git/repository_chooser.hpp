// One row with the repository on screen; a click lists the others. Only for
// folders that hold more than one.
#pragma once

#include "git/repositories.hpp"

#include <bamboo/core/app.hpp>

#include <functional>
#include <memory>

namespace guoi::git {

[[nodiscard]] bamboo::Element repository_chooser(bamboo::Ui& ui, Repositories& repositories, const std::shared_ptr<bamboo::Rect>& place);

} // namespace guoi::git
