#pragma once

#include <raylib.h>
#include <string_view>

namespace safira {

// Center a circular character portrait or story vignette in the given UI area.
void drawPortrait(std::string_view speaker, Rectangle area);

} // namespace safira
