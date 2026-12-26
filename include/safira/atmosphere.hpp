#pragma once

#include "safira/view.hpp"

namespace safira {

// Composite weather onto the 1280 by 720 canvas after grading and before the HUD.
void drawAtmosphere(const View& view, const Player& player);

} // namespace safira
