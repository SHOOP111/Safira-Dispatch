#pragma once

#include "safira/view.hpp"

namespace safira {

// Draw the markings in the 3D pass with back-face culling disabled.
void drawRoute(const View&, const std::vector<Vec>& path, const Target& target);

// Draw the destination seal on the 1280 x 720 canvas before the HUD.
void drawBeacon(const View&, const Target&);

} // namespace safira
