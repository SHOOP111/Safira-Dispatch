#pragma once

#include "safira/base.hpp"
#include <raylib.h>

namespace safira {
struct View {
    Vec focus{};
    float radius{}, seconds{}, night{}, wet{};
    Camera3D camera{};
    Vec player{};
    bool cutaway{true};
    float realSeconds{};
};
} // namespace safira
