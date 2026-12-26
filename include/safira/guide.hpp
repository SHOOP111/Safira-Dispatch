#pragma once

namespace safira {

// Pages are zero-based. Draw on the 1280 x 720 UI canvas after loadUi().
int guideCount();
void drawGuide(int index, float seconds);

} // namespace safira
