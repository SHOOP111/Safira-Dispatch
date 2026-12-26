#include "safira/atmosphere.hpp"
#include "safira/session.hpp"
#include "paint.hpp"

namespace safira {
namespace {

constexpr int width = 1280;
constexpr int height = 720;

float wrap(float value, float period) {
    return value-period*std::floor(value/period);
}

void point(Vec p, Color color) {
    streets::color(color);
    rlVertex2f(p.x,p.y);
}

// Counterclockwise on a canvas where y increases downward. Both ends can
// taper, so falling drops and the rims of ripples share the same batch.
void ribbon(Vec a, Vec b, float from, float to, Color color, float startAlpha) {
    const Vec normal = right(unit(b-a));
    const Color tail = streets::opacity(color,startAlpha);
    point(a-normal*from,tail);
    point(a+normal*from,tail);
    point(b+normal*to,color);
    point(a-normal*from,tail);
    point(b+normal*to,color);
    point(b-normal*to,color);
}

void shower(const View& v, const Player& player, float rain, Color drop) {
    const auto& cam = v.camera;
    const Vec relative = v.focus-Vec{extent*.5f,extent*.5f};
    // Rotating this offset around the city center would send nearby drops
    // racing across an orbit shot. Drift with the focus, independent of yaw.
    const Vec pan{relative.x,.79f*relative.y};
    const Vec forward = unit({cam.target.x-cam.position.x,cam.target.z-cam.position.z});
    const Vec travel = v.cutaway ?
        Vec{dot(player.vel,right(forward)),-.79f*dot(player.vel,forward)} : Vec{};
    const float t = v.realSeconds;
    const float gust = std::sin(.72f*t);
    const float wind = 92.f+34.f*std::cos(.72f*t);
    for (int i = 0; i < 228; ++i) {
        const unsigned key = streets::seed(i+1,51);
        // As the storm ends, reduce the number and brightness of drops.
        const float strength = std::clamp(3.f*rain-2.f*streets::random01(key),0.f,1.f);
        if (strength <= 0) continue;
        const float layer = streets::random01(streets::seed(i,608));
        const float drift = .72f+.49f*layer;
        const float rate = 298.f+308.f*layer;
        const float parallax = 6.f+9.f*layer;
        const float x = 1344.f*streets::random01(streets::seed(i,75))
                      + drift*(92.f*t+47.f*gust)-pan.x*parallax;
        const float y = 784.f*streets::random01(streets::seed(i,96))+rate*t-pan.y*parallax;
        const Vec head{wrap(x,1344)-32,wrap(y,784)-32};
        const Vec velocity = Vec{drift*wind,rate}-travel*parallax;
        const Vec lengthPx = velocity*(.025f+.009f*layer);
        const float opacity = (36.f+51.f*layer)*strength*(1.f-.24f*v.night);
        ribbon(head-lengthPx,head,.21f,.51f+.24f*layer,streets::opacity(drop,opacity),1.f);
    }
}

void streetSplashes(const View& v, float rain, Color water) {
    // A fixed world grid keeps expanding rings still as the camera follows a car.
    // Only paint on roads, away from the player and the busiest parking strip.
    constexpr float size = 4.35f;
    const int cx = static_cast<int>(std::floor(v.focus.x/size));
    const int cy = static_cast<int>(std::floor(v.focus.y/size));
    const int cells = std::clamp(static_cast<int>(v.radius/size)+1,4,18);
    constexpr float clearance = 2.8f;
    const Vec eye{v.camera.position.x,v.camera.position.z};
    const Vec look = v.focus-eye;
    const float elevation = v.camera.position.y-v.camera.target.y;
    const float squash = std::clamp(elevation/std::sqrt(lengthSq(look)+elevation*elevation),.46f,.98f);
    const float rayHeight = std::min(1.f,15.f/std::max(1.f,v.camera.position.y));
    const float scale = std::clamp(52.f/std::max(1.f,v.radius),.62f,1.16f);
    for (int row = cy-cells; row <= cy+cells; ++row) {
        for (int col = cx-cells; col <= cx+cells; ++col) {
            const unsigned key = streets::seed(col,row);
            const float phase = v.realSeconds*1.18f+streets::random01(key);
            const float age = phase-std::floor(phase);
            if (age >= .42f) continue;
            const unsigned hit = streets::seed(static_cast<int>(std::floor(phase)),col+389*row);
            const Vec p{(col+streets::random01(hit))*size,
                        (row+streets::random01(hit^0xa821u))*size};
            if (!onRoad(p) || lengthSq(p-v.player) < clearance*clearance) continue;
            if (dot(look,p-eye)+v.camera.position.y*elevation <= 1) continue;
            const float dx = std::abs(std::remainder(p.x-margin,pitch));
            const float dy = std::abs(std::remainder(p.y-margin,pitch));
            if (std::min(dx,dy) > 3.96f) continue;
            // The graded canvas has no depth buffer. Skip hits whose view
            // ray could enter a building lot before clearing its roof.
            const Vec ray = p+(eye-p)*rayHeight;
            if (std::abs(std::remainder(ray.x-margin,pitch)) > 9.7f &&
                std::abs(std::remainder(ray.y-margin,pitch)) > 9.7f) continue;
            const Vector2 q = GetWorldToScreenEx({p.x,.08f,p.y},v.camera,width,height);
            if (q.x < -8 || q.x > width+8 || q.y < -8 || q.y > height+8) continue;
            const Vec center{q.x,q.y};
            const float life = age/.42f;
            const float radius = (1.31f+3.84f*life)*scale;
            const float alpha = 106.f*rain*(1.f-life)*std::min(1.f,life*9.f);
            Vec a = center+Vec{radius,0};
            for (int i = 1; i <= 10; ++i) {
                const Vec u = streets::radial(i,10);
                const Vec b = center+Vec{radius*u.x,radius*squash*u.y};
                const float fade = (i < 6) ? alpha : alpha*.52f;
                ribbon(a,b,.45f,.45f,streets::opacity(water,fade),fade);
                a = b;
            }
            if (life < .3f) {
                const float h = 3.6f*std::sin(life*10.47f);
                ribbon(center,center+Vec{-.85f,-h},.72f,.49f,streets::opacity(water,alpha),alpha);
            }
        }
    }
}

void lowSun(const View& v, float strength) {
    // Small flecks of sea spray along the corniche, pollen over the gardens.
    const bool shore = v.focus.y > extent-30;
    const float edge = std::clamp((v.focus.y-extent+30)*.075f,0.f,1.f);
    const float garden = std::clamp(std::min(grid(4)-v.focus.x,v.focus.y-grid(8))*.067f,0.f,1.f);
    const float amount = std::max(edge,garden)*strength;
    if (amount < .01f) return;
    const Color hue = streets::blend({255,224,135,255},{187,244,232,255},edge);
    for (int i = 0; i < 18; ++i) {
        const unsigned key = streets::seed(i,182);
        const float phase = streets::random01(key)*2.f*pi;
        const float t = v.realSeconds*(.57f+.18f*streets::random01(key+853u))+phase;
        const float x = wrap(1312.f*streets::random01(streets::seed(i,73))+t*26.f-v.focus.x*8,1312)-16;
        const float y = wrap(752.f*streets::random01(streets::seed(i,95))-t*7.f+std::sin(t)*8.f-v.focus.y*7,752)-16;
        const float opacity = amount*(57.f+29.f*std::sin(t));
        ribbon({x,y},{x+2.81f,y+(shore ? -1.91f : std::cos(t))},
               .31f,1.17f,streets::opacity(hue,opacity),opacity*.38f);
    }
}

} // namespace

void drawAtmosphere(const View& view, const Player& player) {
    const Weather weather = conditions(view.seconds);
    // Pavement dries more slowly than the showers pass.
    const float rain = weather.rain;
    const float light = weather.dusk*(1.f-weather.wet);
    if (rain < .01f && light < .01f) return;
    rlSetTexture(rlGetTextureIdDefault());
    rlBegin(RL_TRIANGLES);
    if (rain >= .01f) {
        const Color water = streets::blend({222,244,249,255},{155,209,222,255},view.night);
        streetSplashes(view,rain,water);
        shower(view,player,rain,water);
    }
    if (light >= .01f) lowSun(view,light);
    rlEnd();
    rlSetTexture(0);
}

} // namespace safira
