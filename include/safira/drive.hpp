#pragma once

#include "safira/base.hpp"

namespace safira {

struct CarSpec {
    std::string_view name;
    float length, width;                    // metres
    float topSpeed, acceleration, brakes;   // m/s, m/s^2, m/s^2
    float steering, grip;                   // rad/s at tight lock, lateral damping (1/s)
};

inline constexpr std::array<CarSpec, static_cast<int>(Model::Count)> carSpecs{{
    // Model        length width speed accel brakes steering grip
    {"Compact",     4.05f, 1.80f, 26,  8.8f, 17,    2.48f,  13},
    {"Taxi",        4.65f, 1.86f, 29,  8.4f, 18,    2.27f,  14},
    {"Van",         5.35f, 2.10f, 22,  6.5f, 14,    1.92f,  11},
    {"Pickup",      5.20f, 2.04f, 27,  8.0f, 16,    2.09f,   9},
    {"Coupe",       4.50f, 1.92f, 35, 11.0f, 21,    2.34f,  15},
    {"Wagon",       4.80f, 1.90f, 28,  8.1f, 19,    2.18f,  16},
}};

constexpr const CarSpec& carSpec(Model model) {
    return carSpecs.at(static_cast<int>(model));
}

} // namespace safira
