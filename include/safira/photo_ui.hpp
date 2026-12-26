#pragma once

#include "safira/view.hpp"
#include <string>

namespace safira {

// Composite after copying the scene for export, in 1280 x 720 canvas pixels.
void drawPhotoUI(const View& view, const std::string& toast);

} // namespace safira
