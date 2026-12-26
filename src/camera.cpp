#include "safira/camera.hpp"
#include "safira/session.hpp"

namespace safira {
namespace {

float baseWidth(const Player& p) {
    if (p.car < 0) return 45;
    // Ease out at both ends so creeping in traffic or approaching maximum
    // speed doesn't continually change the scale of the streets.
    const float t = std::min(1.0f, length(p.vel)/32);
    return 55 + 35*t*t*(3 - 2*t);
}

float response(float rate, float dt) {
    return 1 - std::exp(-rate*dt);
}

} // namespace

void CameraRig::reset(const Player& p) {
    anchor_ = p.pos;
    lead_ = {};
    width_ = baseWidth(p)*zoom_;
}

void CameraRig::zoom(float wheel) {
    zoom_ = std::clamp(zoom_*std::exp(-0.105f*wheel), 0.78f, 1.30f);
}

View CameraRig::frame(const Player& p, float seconds, float realSeconds, float dt, bool title) {
    View view;
    const Weather weather = conditions(seconds);
    view.seconds = seconds;
    view.realSeconds = realSeconds;
    view.night = weather.night;
    view.wet = weather.wet;
    view.player = p.pos;
    view.cutaway = !title;

    float width;
    float targetHeight = 0;
    if (title) {
        // Frame the mosque behind the open half of the title screen. Raising
        // the target keeps both minaret tips and the street in the shot.
        view.focus = {308.5f + 0.85f*std::sin(realSeconds*0.16f),
                      334.0f + 0.72f*std::sin(realSeconds*0.23f)};
        targetHeight = 4.8f;
        width = 87.5f + 1.2f*std::sin(realSeconds*0.13f);
        width_ = 0; // Recenter immediately when returning to play.
    } else {
        if (width_ <= 0 || lengthSq(p.pos-anchor_) > 16*16) reset(p);
        dt = std::clamp(dt, 0.0f, 0.10f);
        const float requested = baseWidth(p)*zoom_;
        width_ += (requested-width_)*response(requested > width_ ? 4.5f : 2.7f, dt);
        width = width_;

        // Follow position closely but allow the view ahead more time to
        // settle through a skid, a sharp turn or a change into reverse.
        anchor_ += (p.pos-anchor_)*response(18,dt);
        const Vec ahead = p.vel*(p.car >= 0 ? 0.41f : 0.27f);
        lead_ += (ahead-lead_)*response(5.9f,dt);
        const Vec offset = anchor_ + lead_ - p.pos;
        const float limit = 0.132f*width;
        view.focus = p.pos + (lengthSq(offset) > limit*limit ? unit(offset)*limit : offset);
    }

    // Width is the visible span at the focus plane of the 1280 x 720 canvas.
    // Keep the lens fixed and move the camera along the same ray for zoom.
    constexpr float aspect = 16.0f/9.0f, fov = 35;
    constexpr float pitchDown = 58*pi/180;
    const float arm = width/(2*aspect*std::tan(fov*pi/360));
    const Vector3 target{view.focus.x, targetHeight, view.focus.y};
    view.camera.position = {target.x, target.y + arm*std::sin(pitchDown),
                            target.z + arm*std::cos(pitchDown)};
    view.camera.target = target;
    view.camera.up = {0,1,0};
    view.camera.fovy = fov;
    view.camera.projection = CAMERA_PERSPECTIVE;
    view.radius = 0.90f*width + targetHeight;
    return view;
}

} // namespace safira
