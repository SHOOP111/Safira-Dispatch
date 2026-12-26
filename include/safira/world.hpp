#pragma once

#include "safira/base.hpp"

namespace safira {

// Block (x,y) has its northwest corner at (grid(x),grid(y)). Park blocks
// are public green space with no building footprint, including at the edges.
bool parkBlock(int column, int row);

} // namespace safira
