#include "safira/photo.hpp"

namespace safira {
namespace {

constexpr float aspect = 16.0f/9.0f;
constexpr float degree = pi/180;

float axis(int positive, int negative) {
    return static_cast<float>(IsKeyDown(positive)) - static_cast<float>(IsKeyDown(negative));
}

} // namespace

void Photo::start(const View& current) {
    original_ = current;
    overlay_ = true;
    resetPose();
}

void Photo::resetPose() {
    const Camera3D& camera = original_.camera;
    const Vec forward{camera.target.x-camera.position.x, camera.target.z-camera.position.z};
    const float height = camera.position.y-camera.target.y;
    focus_ = original_.focus;
    azimuth_ = std::atan2(forward.y,forward.x);
    elevation_ = std::atan2(height,length(forward));
    const float arm = std::sqrt(lengthSq(forward) + height*height);
    width_ = 2*arm*aspect*std::tan(camera.fovy*degree/2);
    moved_ = panned_ = false;
}

View Photo::frame(float realSeconds, float dt) {
    View view = original_;
    view.realSeconds = realSeconds;
    if (IsKeyPressed(KEY_C)) overlay_ = !overlay_;
    if (IsKeyPressed(KEY_R)) {
        resetPose();
        return view;
    }
    dt = std::clamp(dt, 0.0f, 0.1f);
    const float orbit = axis(KEY_A,KEY_D);
    const float tilt = axis(KEY_W,KEY_S);
    const Vec pan{axis(KEY_RIGHT,KEY_LEFT),axis(KEY_UP,KEY_DOWN)};
    const float wheel = GetMouseWheelMove();
    if (orbit || tilt || wheel || lengthSq(pan) > 0) moved_ = true;
    if (!moved_) return view;

    azimuth_ = std::remainder(azimuth_ + orbit*(57*degree)*dt, 2*pi);
    elevation_ = std::clamp(elevation_ + tilt*(30*degree)*dt, 40*degree, 79*degree);
    width_ = std::clamp(width_*std::exp(-wheel*0.12f), 8.0f, 118.0f);
    const Vec forward = direction(azimuth_);
    if (lengthSq(pan) > 0) {
        // The arrow keys follow the frame even after orbiting to face south.
        const Vec move = unit(right(forward)*pan.x + forward*pan.y);
        focus_ += move*(width_*0.46f*dt);
        focus_.x = std::clamp(focus_.x, 0.0f, extent);
        focus_.y = std::clamp(focus_.y, 0.0f, extent);
        panned_ = true;
    }
    view.focus = focus_;
    view.cutaway = original_.cutaway && !panned_;

    // Stop the camera above the tallest roofs, then use a longer lens for
    // close-ups. Keep the width at the target plane exact as the arm moves.
    const float down = std::sin(elevation_), along = std::cos(elevation_);
    const float minArm = 41.5f/down;
    const float wideArm = width_/(2*aspect*std::tan(17.5f*degree));
    const float arm = std::max(minArm,wideArm);
    const float slope = width_/(2*aspect*arm);
    const float height = original_.camera.target.y;
    const Vec eye = focus_ - forward*(along*arm);
    view.camera.target = {focus_.x,height,focus_.y};
    view.camera.position = {eye.x,height + down*arm,eye.y};
    view.camera.up = {0,1,0};
    view.camera.fovy = 2*std::atan(slope)/degree;

    // Intersect the upper corners of the perspective frustum with the street.
    // At shallow angles the far pavement extends well beyond half the width.
    const float depth = view.camera.position.y/(down-along*slope);
    const float across = depth*slope*aspect;
    const float ahead = depth*(along+down*slope)-arm*along;
    // Keep foreground towers in range even when a tight crop hides their bases.
    view.radius = std::max(36.0f, std::sqrt(across*across + ahead*ahead)+8);
    return view;
}

} // namespace safira
