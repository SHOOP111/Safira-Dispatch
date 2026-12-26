#pragma once

#include "safira/view.hpp"

namespace safira {

class Photo {
public:
    void start(const View& current);
    View frame(float realSeconds, float dt);
    bool overlay() const { return overlay_; }

private:
    void resetPose();
    View original_{};
    Vec focus_{};
    float azimuth_{}, elevation_{}, width_{}, arm_{};
    bool overlay_{true}, moved_{}, panned_{};
};

} // namespace safira
