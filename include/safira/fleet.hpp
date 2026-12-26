#pragma once

#include "safira/base.hpp"

namespace safira {

// A 1280 x 720 gallery. The selected index follows Model declaration order.
void drawFleet(const std::vector<Car>& cars, int selected, float seconds);
int fleetHit(Vec mouse); // -1 outside the six model cards

} // namespace safira
