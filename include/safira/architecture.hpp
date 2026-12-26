#pragma once

#include "safira/view.hpp"

namespace safira {

// Call inside the world camera pass, after the street surfaces.
void drawArchitecture(const City& city, const View& view);

} // namespace safira
