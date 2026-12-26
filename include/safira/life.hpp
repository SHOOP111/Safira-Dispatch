#pragma once

#include "safira/base.hpp"

namespace safira {

// Signals use the same simulation clock as live(). Both tests are false at red.
bool amberLight(int column, int row, bool eastWest, float seconds);

} // namespace safira
