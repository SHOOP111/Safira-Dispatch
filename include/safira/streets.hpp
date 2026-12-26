#pragma once

#include "safira/view.hpp"

namespace safira {

// Draw first in the double-sided 3D pass, before buildings and actors.
void drawStreets(const City& city, const View& view);

} // namespace safira
