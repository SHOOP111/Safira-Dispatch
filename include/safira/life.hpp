#pragma once

#include "safira/base.hpp"

namespace safira {

// Signals use the same simulation clock as live(). Both tests are false at red.
bool amberLight(int column, int row, bool eastWest, float seconds);

// On loading a saved game, leave the courier's location and their parked fleet clear.
void populate(const City&, Life&, const Player&, const std::vector<Car>& cars);

} // namespace safira
