#pragma once

#include "safira/view.hpp"

namespace safira {

class CameraRig {
public:
    void reset(const Player&);
    void zoom(float wheel);
    View frame(const Player&, float seconds, float realSeconds, float dt, bool title);

private:
    Vec anchor_{}, lead_{};
    float width_{}, zoom_{1};
};

} // namespace safira
