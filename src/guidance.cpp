#include "safira/guidance.hpp"

#include <rlgl.h>

namespace safira {
namespace {

constexpr Color ink{6, 29, 39, 255}, cream{255, 245, 219, 255};
constexpr Color brass{255, 198, 93, 255}, mint{106, 233, 207, 255}, coral{255, 126, 100, 255};

Color accent(const Target& target) {
    switch (target.guidance) {
    case Guidance::Job: return mint;
    case Guidance::Pin: return coral;
    default: return brass;
    }
}

Color alpha(Color c, float a) {
    c.a = static_cast<unsigned char>(std::clamp(a, 0.f, 255.f));
    return c;
}

// Ground marks sit just above the paving, below wheel hubs. Keep depth
// testing on so a vehicle or building hides the path behind it.
void flat(Vec a, Vec b, Vec c, Vec d, float y, Color tint) {
    rlColor4ub(tint.r, tint.g, tint.b, tint.a);
    rlVertex3f(a.x, y, a.y);
    rlVertex3f(b.x, y, b.y);
    rlVertex3f(c.x, y, c.y);
    rlVertex3f(a.x, y, a.y);
    rlVertex3f(c.x, y, c.y);
    rlVertex3f(d.x, y, d.y);
}

void arrow(Vec p, Vec forward, float size, Color color, float glint) {
    const Vec f = forward * size, side = right(f);
    // Split tail and a short dash recall the chevrons in the dispatch board.
    auto paint = [&](float border, float y, Color tint) {
        const Vec tip = p + f * (0.68f + border);
        const Vec notch = p + f * (0.19f - border);
        for (float sign : {-1.f, 1.f}) {
            const Vec wing = p + side * (sign * (0.53f + border));
            flat(notch, tip, wing + f * 0.10f, wing - f * (0.26f + border), y, tint);
        }
        const Vec half = side * (0.135f + border);
        const Vec head = p + f * border, tail = p - f * (0.64f + border);
        flat(tail - half, head - half, head + half, tail + half, y, tint);
    };
    paint(0.085f, 0.068f, alpha(ink, 175));
    paint(0, 0.081f, alpha(color, 205 + 50 * glint));
    if (glint > 0.6f) {
        const Vec m = p + f * 0.425f;
        const float s = (glint - 0.6f) * 0.48f;
        flat(m + f*s, m + side*s, m - f*s, m - side*s, 0.088f, cream);
    }
}

void stopMark(Vec p, Color color, float seconds) {
    const float beat = 0.5f + 0.5f * std::sin(3 * seconds);
    // Eight breaks line up with the inlaid tiles at each public entrance.
    constexpr int sides = 64;
    for (int i = 0; i < sides; ++i) {
        const Vec a = direction(2*pi*i / sides), b = direction(2*pi*(i+1) / sides);
        auto arc = [&](float r, float w, float y, Color c) {
            flat(p + a*r, p + b*r, p + b*(r-w), p + a*(r-w), y, c);
        };
        arc(1.58f, 0.28f, 0.07f, alpha(ink, 172));
        if (i % 8 != 0) arc(1.515f, 0.15f, 0.08f, color);
        arc(1.76f + beat * 0.34f, 0.055f, 0.073f, alpha(color, 190 - 130 * beat));
    }
}

// Find progress on the cached line. A moving car can travel several metres
// between path updates, so skip arrows that it has already passed.
float remaining(const std::vector<Vec>& path, Vec player) {
    float best = extent * extent * 2, left = 0, tail = 0;
    for (std::size_t i = path.size(); i > 1; --i) {
        const Vec end = path[i-1], back = path[i-2] - end;
        const float span = length(back);
        if (span < 0.001f) continue;
        const Vec dir = back / span;
        const float along = std::clamp(dot(player - end, dir), 0.f, span);
        const float dist2 = lengthSq(player - (end + dir*along));
        if (dist2 < best) {
            best = dist2;
            left = tail + along;
        }
        tail += span;
    }
    return left;
}

Vec project(const View& view, Vec pos, float y = 0) {
    const auto p = GetWorldToScreenEx({pos.x, y, pos.y}, view.camera, 1280, 720);
    return {p.x, p.y};
}

// Clip a bearing to the space between HUD panels. The two sloping edges
// keep the marker clear of the objective card and mini-map.
constexpr Vec center{640, 360};
float topLimit(bool pin) { return 360 - (pin ? 228.f : 173.f) + 0.26f*190; }
float fit(Vec offset, bool pin, Vec origin = {}) {
    const Vec d = offset - origin;
    auto edge = [&](Vec normal, float bound) {
        return dot(d, normal) / std::max(0.001f, bound - dot(origin, normal));
    };
    return std::max({1.f, edge({1,0}, 605), edge({-1,0}, 605), edge({0,-1}, 229),
                     edge({0,1}, 163), edge({-.26f,-1}, topLimit(pin)), edge({-.20f,1}, 169)});
}

Vector2 xy(Vec p) { return {p.x, p.y}; }

void seal(Vec p, Vec facing, Color color, float pulse) {
    const Vec side = right(facing);
    const Vec tip = p + facing * (25 + pulse * 3);
    const Vec root = p + facing * 10;
    DrawCircleV(xy(p + Vec{0, 2}), 18, alpha(ink, 95));
    DrawTriangle(xy(tip), xy(root - side*11), xy(root + side*11), ink);
    DrawCircleV(xy(p), 16, ink);
    DrawTriangle(xy(tip - facing*4), xy(root - side*7), xy(root + side*7), color);
    DrawRing(xy(p), 12, 14, 0, 360, 36, color);
    const Vec x{8, 0}, y{0, 9};
    DrawTriangle(xy(p - x), xy(p + x), xy(p - y), cream);
    DrawTriangle(xy(p - x), xy(p + y), xy(p + x), color);
    DrawCircleV(xy(p), 2.4f, ink);
}

} // namespace

void drawRoute(const View& view, const std::vector<Vec>& path, const Target& target) {
    if (!target.active || !view.cutaway) return;
    const Color color = accent(target);
    const float radius = view.radius + 3;
    const auto visible = [&](Vec p) { return lengthSq(p - view.focus) <= radius*radius; };
    const float scale = std::clamp(view.radius / 49, 0.76f, 1.45f);
    const float left = remaining(path, view.player);
    rlBegin(RL_TRIANGLES);
    // Anchor the marks at the far end of each leg. The intervals then stay
    // fixed on the street as the first leg shortens or the camera zooms.
    float tail = 0;
    for (std::size_t i = path.size(); i > 1 && tail < left; --i) {
        const Vec end = path[i-1], delta = end - path[i-2];
        const float span = length(delta);
        if (span < 0.001f) continue;
        const Vec forward = delta / span;
        const float limit = std::min(span - 1.0f, left - tail - 2.1f);
        for (float s = i == path.size() ? 3.4f : 1.65f; s < limit; s += 4.0f) {
            const Vec pos = end - forward*s;
            if (!visible(pos) || lengthSq(pos - target.pos) < 8) continue;
            const float wave = 0.5f + 0.5f * std::sin((s + tail)*0.36f + 4*view.realSeconds);
            arrow(pos, forward, scale, color, wave);
        }
        tail += span;
    }
    if (visible(target.pos)) stopMark(target.pos, color, view.realSeconds);
    rlEnd();
}

void drawBeacon(const View& view, const Target& target) {
    if (!target.active || !view.cutaway) return;
    const float pulse = 0.5f + 0.5f * std::sin(3*view.realSeconds);
    const bool pin = target.guidance == Guidance::Pin;
    // The driving camera leads the player. Use the projected courier as
    // the origin of the bearing, with a small inset at the HUD boundary.
    const Vec player = project(view, view.player);
    Vec origin = player - center;
    const float clip = fit(origin, pin);
    if (clip > 1) origin *= 0.98f / clip;
    // A distant point behind the perspective camera projects on the opposite
    // side of the canvas. A short step on the same ground ray gives its true
    // bearing, including at the exact depth of the eye.
    const bool farAway = lengthSq(target.pos - view.focus) > view.radius * view.radius;
    const Vec toward = unit(target.pos - view.player);
    const Vec offset = farAway ? origin + (project(view, view.player + toward*4) - player)*100
                               : project(view, target.pos) - center;
    // Raise the seal above the person or parked car at a nearby stop. Ease
    // the lift out at the edge so it changes into a bearing without jumping.
    const float beyond = fit(offset, pin) - 1;
    Vec position = offset;
    if (!farAway && beyond < 0.45f) {
        const float rise = center.y + offset.y - project(view, target.pos, 2.1f).y;
        const float lift = std::clamp(rise + 27, 38.f, 90.f) + pulse*3;
        // Near the top, swing the seal alongside the target as it reaches
        // the HUD. Simply clamping it would cover the stop and flip the tip.
        const float top = std::max(-229.f, -topLimit(pin) - 0.26f*offset.x);
        const float angle = pi * std::clamp(1 - (offset.y - top) / lift, 0.f, 1.f);
        position += Vec{std::sin(angle), -std::cos(angle)} * (lift * (1 - beyond / 0.45f));
    }
    position = origin + (position - origin) / fit(position, pin, origin);
    Vec aim = offset - position;
    if (lengthSq(aim) < 1) aim = offset - origin;
    seal(center + position, unit(aim), accent(target), pulse);
}

} // namespace safira
