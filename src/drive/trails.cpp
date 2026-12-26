#include "safira/trails.hpp"
#include "safira/drive.hpp"
#include "safira/view.hpp"
#include <raymath.h>
#include <rlgl.h>

namespace safira {
namespace {

// Rear hub distances from the center in the six vehicle meshes.
constexpr std::array<float, static_cast<int>(Model::Count)> axles{
    1.30f, 1.49f, 1.71f, 1.68f, 1.49f, 1.53f
};

float saturate(float x) { return std::clamp(x, 0.0f, 1.0f); }

} // namespace

void Trails::reset() {
    // Storage is reused. Only the occupied entries in each pool are ever read.
    nextTrack_ = count_ = trackCount_ = 0;
    seed_ = 0x986147u;
    car_ = -1;
    lastAxle_ = {};
    spray_ = dust_ = cooldown_ = 0;
}

float Trails::random() {
    // Keep visual variation independent of traffic, jobs and camera frame rate.
    seed_ = seed_*1664525u + 1013904223u;
    return static_cast<float>(seed_ >> 8) / 16777216.0f;
}

Trails::Fleck& Trails::spawn(Kind kind, Vec pos, Vec velocity) {
    Fleck& p = flecks_[count_++];
    p = {};
    p.kind = kind;
    p.pos = pos;
    p.vel = velocity;
    p.height = 0.11f;
    return p;
}

void Trails::age(float dt, float wet) {
    // An equal wash rate keeps the oldest marks at the front of the ring.
    while (trackCount_) {
        const auto first = (nextTrack_ + tracks_.size() - trackCount_) % tracks_.size();
        if (tracks_[first].age < tracks_[first].life) break;
        --trackCount_;
    }
    for (std::size_t i = 0; i < trackCount_; ++i) {
        auto& track = tracks_[(nextTrack_ + tracks_.size() - i - 1) % tracks_.size()];
        track.age += dt*(1 + 2*wet);
    }
    cooldown_ = std::max(0.0f, cooldown_-dt);
    for (std::size_t i = 0; i < count_;) {
        Fleck& p = flecks_[i];
        p.age += dt;
        p.pos += p.vel*dt;
        p.height += p.rise*dt;
        if (p.kind == Kind::Spark || p.kind == Kind::Drop) {
            p.rise -= 12.0f*dt;
            if (p.height < 0.055f && p.kind == Kind::Spark && p.rise < -1.8f) {
                p.height = 0.055f;
                p.rise *= -0.36f;
                p.vel *= 0.63f;
            }
        } else {
            p.vel *= std::max(0.0f, 1-2.5f*dt);
            p.rise *= std::max(0.0f, 1-1.4f*dt);
        }
        if (p.age >= p.life || p.height < 0.05f) {
            p = flecks_[--count_];
            continue;
        }
        ++i;
    }
}

void Trails::sparks(const Car& car, float strength) {
    if (strength < 0.11f || cooldown_ > 0) return;
    cooldown_ = 0.11f;
    const CarSpec& spec = carSpec(car.model);
    const Vec nose = direction(car.yaw), side = right(nose);
    // The velocity lost in the collision points toward the struck face, even
    // in a sideways slide. Project it onto the perimeter of the body.
    Vec hit = unit(lastVel_ - car.vel);
    if (lengthSq(hit) < 0.5f) hit = nose;
    const float axial = dot(hit,nose), across = dot(hit,side);
    const float range = 0.5f / std::max(std::abs(axial)/spec.length, std::abs(across)/spec.width);
    const Vec contact = car.pos + hit*range;
    const Vec tangent = right(hit);
    const int count = 4 + static_cast<int>(strength*15);
    for (int i = 0; i < count && count_ < flecks_.size(); ++i) {
        const float sign = i%2 == 0 ? 1.0f : -1.0f;
        const Vec scatter = tangent*sign;
        const float speed = 2.6f + random()*(3 + 5*strength);
        const Vec velocity = scatter*speed - hit*(random()*3);
        auto& p = spawn(Kind::Spark, contact + scatter*(random()*0.42f), velocity);
        p.height = 0.33f + random()*0.28f;
        p.rise = 0.4f + random()*(1.5f + strength*2);
        p.life = 0.19f + random()*(0.18f + strength*0.24f);
        p.size = 0.029f + random()*0.037f;
        p.opacity = 0.7f + random()*0.3f;
    }
}

void Trails::plume(const Car& car, Vec axle, Vec side, float wet, float skid, float dt) {
    const float speed = length(car.vel);
    const float pace = saturate((speed-3)/17);
    if (pace == 0) return;
    const bool paved = onRoad(axle);
    const float dust = (1-wet)*std::max(skid, paved ? 0.0f : 0.42f*pace);
    // Fractional counters emit at a speed-dependent rate, always in pairs.
    spray_ += dt*wet*pace*(25 + 9*skid);
    dust_ += dt*dust*(7 + 12*pace);
    const Vec travel = unit(car.vel);
    const Vec outward = unit(side);
    while (spray_ >= 1) {
        --spray_;
        for (float sign : {-1.0f, 1.0f}) {
            if (count_ + 2 > flecks_.size()) return;
            const Vec hub = axle + side*sign;
            const Vec fan = outward*sign*(0.75f + 2.5f*random());
            auto& drop = spawn(Kind::Drop, hub, fan - travel*(1.3f + 2*random()));
            drop.rise = 0.85f + random()*1.9f;
            drop.size = 0.023f + 0.024f*random();
            drop.opacity = 0.48f + 0.34f*random();
            drop.life = 0.22f + 0.17f*random();
            auto& mist = spawn(Kind::Mist, hub, fan*0.45f + car.vel*0.12f);
            mist.rise = 0.7f + 1.4f*random();
            mist.size = 0.33f + 0.22f*random();
            mist.opacity = 0.25f + 0.20f*wet;
            mist.life = 0.25f + 0.14f*random();
        }
    }
    while (dust_ >= 1) {
        --dust_;
        for (float sign : {-1.0f, 1.0f}) {
            if (count_ == flecks_.size()) return;
            const float spread = random()*1.2f;
            const Vec velocity = outward*sign*spread + car.vel*(0.06f + random()*0.09f);
            auto& p = spawn(paved ? Kind::Smoke : Kind::Dust, axle + side*sign, velocity);
            p.rise = 0.75f + 1.2f*random();
            p.size = 0.54f + 0.38f*random();
            p.opacity = 0.28f + 0.23f*dust;
            p.life = 0.51f + 0.37f*random();
        }
    }
}

void Trails::advance(const Player& player, const std::vector<Car>& cars, const Motion& motion,
                     float wet, float dt) {
    if (dt <= 0) return;
    wet = saturate(wet);
    age(dt,wet);
    if (player.car < 0 || player.car >= static_cast<int>(cars.size())) {
        car_ = -1;
        return;
    }
    const Car& car = cars[player.car];
    const Vec nose = direction(car.yaw);
    const Vec axle = car.pos - nose*axles[static_cast<int>(car.model)];
    const Vec side = right(nose)*(carSpec(car.model).width*0.5f - 0.095f);
    const float ink = saturate((motion.skid-0.08f)*1.3f)*(1-0.6f*wet);
    const bool fresh = car_ != player.car || motion.entered || lengthSq(car.pos-lastPos_) > 4;
    if (fresh) {
        // Switching vehicles or resuming a save must never bridge two tracks.
        lastAxle_ = {axle,side,0};
        spray_ = dust_ = cooldown_ = 0;
    } else {
        sparks(car, motion.impact);
    }
    if (ink == 0 && lastAxle_.ink == 0) {
        lastAxle_ = {axle,side,0};
    } else if (lengthSq(axle-lastAxle_.center) >= 0.04f || ink == 0) {
        const Axle now{axle,side,ink};
        Track& track = tracks_[nextTrack_];
        track = {lastAxle_, now, 0.132f + 0.009f*player.grip, 0, 7.0f, onRoad(axle)};
        nextTrack_ = (nextTrack_+1) % tracks_.size();
        trackCount_ = std::min(trackCount_+1, tracks_.size());
        lastAxle_ = now;
    }
    plume(car, axle, side, wet, ink, dt);
    car_ = player.car;
    lastPos_ = car.pos;
    lastVel_ = car.vel;
}

namespace {

Vector3 world(Vec pos, float height) { return {pos.x, height, pos.y}; }

void vertex(Vector3 point, Color c, float alpha) {
    rlColor4ub(c.r, c.g, c.b, static_cast<unsigned char>(255*saturate(alpha)));
    rlVertex3f(point.x,point.y,point.z);
}

// A denser band down the middle with a feathered edge on each side.
void rubber(Vec a, Vec b, Vec u, Vec v, Color ink, float start, float end) {
    auto edge = [&](float left, float right, float l, float r) {
        constexpr float height = 0.043f;
        const Vector3 al = world(a + u*left, height), ar = world(a + u*right, height);
        const Vector3 bl = world(b + v*left, height), br = world(b + v*right, height);
        vertex(al, ink, start*l); vertex(bl, ink, end*l); vertex(br, ink, end*r);
        vertex(al, ink, start*l); vertex(br, ink, end*r); vertex(ar, ink, start*r);
    };
    edge(-1.2f, -0.67f, 0, 1);
    edge(-0.67f, 0.67f, 1, 1);
    edge(0.67f, 1.2f, 1, 0);
}

struct Billboard {
    Vector3 look, across, up;

    explicit Billboard(const Camera3D& camera) {
        look = Vector3Normalize(Vector3Subtract(camera.target,camera.position));
        across = Vector3Normalize(Vector3CrossProduct(look,camera.up));
        up = Vector3CrossProduct(across,look);
    }

    // A vertex gradient avoids a texture switch for each short-lived wisp.
    void puff(Vector3 pos, Color color, float size, float opacity) const {
        constexpr Vec ring[] = {
            {1,0},{0.707f,0.707f},{0,1},{-0.707f,0.707f},
            {-1,0},{-0.707f,-0.707f},{0,-1},{0.707f,-0.707f}
        };
        const Vector3 x = Vector3Scale(across,size);
        const Vector3 y = Vector3Scale(up,size*0.79f);
        Vector3 previous = Vector3Add(pos,x);
        for (int i = 1; i <= 8; ++i) {
            const Vec p = ring[i%8];
            const Vector3 next = Vector3Add(pos,Vector3Add(Vector3Scale(x,p.x),Vector3Scale(y,p.y)));
            vertex(pos,color,opacity);
            vertex(previous,color,0);
            vertex(next,color,0);
            previous = next;
        }
    }

    void streak(Vector3 pos, Vector3 speed, bool spark, float size, float opacity) const {
        const Vector3 tail = Vector3Subtract(pos,Vector3Scale(speed,spark ? 0.066f : 0.042f));
        const Vector3 axis = Vector3Normalize(Vector3CrossProduct(look,speed));
        const Vector3 width = Vector3Scale(axis,size);
        const Vector3 tip = Vector3Add(pos,Vector3Scale(speed,0.012f));
        const Color core = spark ? Color{255,246,184,255} : Color{220,246,251,255};
        const Color fade = spark ? Color{255,116,33,255} : Color{120,188,220,255};
        vertex(Vector3Subtract(pos,width),core,opacity);
        vertex(Vector3Add(pos,width),core,opacity);
        vertex(tip,core,opacity*0.7f);
        vertex(Vector3Subtract(pos,width),core,opacity);
        vertex(Vector3Add(pos,width),core,opacity);
        vertex(tail,fade,0);
        if (spark) puff(pos,fade,size*4.4f,opacity*0.44f);
    }
};

} // namespace

void Trails::draw(const View& view) const {
    if (!trackCount_ && !count_) return;
    const float limit = (view.radius+3)*(view.radius+3);
    const Billboard camera(view.camera);
    // Keep depth testing against the opaque world, but let the transparent
    // fringes of overlapping puffs show through one another.
    rlDrawRenderBatchActive();
    rlDisableDepthMask();
    rlBegin(RL_TRIANGLES);
    for (std::size_t i = 0; i < trackCount_; ++i) {
        const auto& s = tracks_[(nextTrack_ + tracks_.size() - trackCount_ + i) % tracks_.size()];
        if (lengthSq(s.to.center-view.focus) > limit) continue;
        const float alpha = saturate((s.life-s.age)/3)*(s.paved ? 0.66f : 0.39f);
        const Color ink = s.paved ? Color{23,22,37,255} : Color{85,63,49,255};
        const Vec u = unit(s.from.side)*s.halfWidth, v = unit(s.to.side)*s.halfWidth;
        for (float sign : {-1.0f,1.0f}) {
            rubber(s.from.center + s.from.side*sign, s.to.center + s.to.side*sign, u,v,ink,
                   s.from.ink*alpha, s.to.ink*alpha);
        }
    }
    // Fine droplets and hot streaks sit in front of diffuse dust and mist.
    for (bool sharp : {false,true}) {
        for (std::size_t i = 0; i < count_; ++i) {
            const Fleck& p = flecks_[i];
            const bool spark = p.kind == Kind::Spark;
            if (sharp != (spark || p.kind == Kind::Drop)) continue;
            if (lengthSq(p.pos - view.focus) > limit) continue;
            const float t = p.age/p.life;
            const Vector3 pos = world(p.pos,p.height);
            if (sharp) {
                camera.streak(pos, world(p.vel,p.rise), spark, p.size,
                              p.opacity*(1-t*t));
            } else {
                const Color tint = p.kind == Kind::Dust ? Color{213,173,117,255} :
                                   p.kind == Kind::Mist ? Color{175,218,236,255} :
                                                         Color{216,216,211,255};
                const float fade = (1-t)*(1-0.32f*view.night);
                camera.puff(pos,tint,p.size*(0.27f+0.94f*t),p.opacity*fade);
            }
        }
    }
    rlEnd();
    rlDrawRenderBatchActive();
    rlEnableDepthMask();
}

} // namespace safira
