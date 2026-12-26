#pragma once

#include "safira/streets.hpp"
#include <rlgl.h>

namespace safira::streets {

constexpr Color bone{255, 238, 197, 255};
constexpr Color brass{232, 163, 69, 255};
constexpr Color enamel{27, 108, 111, 255};
constexpr Color iron{39, 62, 73, 255};
constexpr Color clay{198, 98, 67, 255};
constexpr Color ink{43, 35, 63, 255};
constexpr Vec sunCast{.48f, .32f};
constexpr float pavement = .032f;

inline unsigned char byte(float v) {
    return static_cast<unsigned char>(std::clamp(v, 0.f, 255.f));
}
inline Color opacity(Color c, float a) {
    c.a = byte(a);
    return c;
}
inline Color tone(Color c, float t) {
    return {byte(c.r*t), byte(c.g*t), byte(c.b*t), c.a};
}
inline Color blend(Color a, Color b, float t) {
    return {byte(a.r+(b.r-a.r)*t), byte(a.g+(b.g-a.g)*t), byte(a.b+(b.b-a.b)*t), a.a};
}
inline unsigned seed(int x, int y) {
    unsigned n = static_cast<unsigned>(x)*73856093u ^ static_cast<unsigned>(y)*19349663u;
    n ^= n >> 15;
    n *= 2246822519u;
    return n ^ (n >> 13);
}
inline float random01(unsigned key) {
    return static_cast<float>((key*1664525u+1013904223u) >> 16) / 65535.f;
}
inline Vec radial(int i, int count) {
    static const auto points = [] {
        std::array<Vec, 96> out{};
        for (int j = 0; j < 96; ++j) out[j] = direction((pi/48.f)*j);
        return out;
    }();
    return points[(i % count)*96/count];
}

// A local x axis along a street makes the same details work on all four sides.
struct Frame {
    Vec p;
    Vec x{1, 0};
    Vec operator()(float along, float across) const { return p + along*x + across*right(x); }
};

inline Vector3 xyz(Vec p, float h) { return {p.x, h, p.y}; }
inline void color(Color c) { rlColor4ub(c.r, c.g, c.b, c.a); }
inline void vert(Vector3 p) { rlVertex3f(p.x, p.y, p.z); }
inline void tri(Vector3 a, Vector3 b, Vector3 c, Color tint) {
    color(tint);
    vert(a); vert(b); vert(c);
}
inline void quad(Vector3 a, Vector3 b, Vector3 c, Vector3 d, Color tint) {
    color(tint);
    vert(a); vert(b); vert(c);
    vert(a); vert(c); vert(d);
}
inline void flat(Vec a, Vec b, Vec c, Vec d, float h, Color tint) {
    quad(xyz(a,h), xyz(b,h), xyz(c,h), xyz(d,h), tint);
}
inline void patch(Vec center, float w, float d, float h, Color tint, Vec x = {1,0}) {
    const Vec u = x * (w*.5f), v = right(x) * (d*.5f);
    flat(center-u-v, center+u-v, center+u+v, center-u+v, h, tint);
}
inline void stroke(Vec a, Vec b, float w, float h, Color tint) {
    const Vec v = right(unit(b-a))*(w*.5f);
    flat(a-v, b-v, b+v, a+v, h, tint);
}
inline void disc(Vec p, float rx, float rz, float h, Color tint, int count = 12) {
    Vec last = p + Vec{rx,0};
    for (int i = 1; i <= count; ++i) {
        const Vec u = radial(i,count);
        const Vec q = p+Vec{rx*u.x,rz*u.y};
        tri(xyz(p,h), xyz(last,h), xyz(q,h), tint);
        last = q;
    }
}
inline void ring(Vec p, float outer, float inner, float h, Color tint, int count = 16) {
    for (int i = 0; i < count; ++i) {
        const Vec a = radial(i,count), b = radial(i+1,count);
        flat(p+outer*a, p+outer*b, p+inner*b, p+inner*a, h, tint);
    }
}
inline void glow(Vec p, float rx, float rz, float h, Color tint) {
    const Color fade = opacity(tint,0);
    Vec last = p + Vec{rx,0};
    for (int i = 1; i <= 16; ++i) {
        const Vec d = radial(i,16);
        const Vec next = p + Vec{d.x*rx,d.y*rz};
        color(tint);
        vert(xyz(p,h));
        color(fade);
        vert(xyz(last,h)); vert(xyz(next,h));
        last = next;
    }
}
inline float sideLight(Vec outward) {
    return .79f - .17f*outward.x - .10f*outward.y;
}
inline void wall(Vec a, Vec b, float lo, float hi, Color tint) {
    quad(xyz(a,lo), xyz(b,lo), xyz(b,hi), xyz(a,hi), tint);
}
inline void box(Vec center, float w, float d, float lo, float hi, Color tint, Vec x = {1,0}) {
    const Vec y = right(x), u = x * (w*.5f), v = y * (d*.5f);
    const Vec a=center-u-v, b=center+u-v, c=center+u+v, e=center-u+v;
    wall(a,b,lo,hi,tone(tint,sideLight(-y)));
    wall(b,c,lo,hi,tone(tint,sideLight(x)));
    wall(c,e,lo,hi,tone(tint,sideLight(y)));
    wall(e,a,lo,hi,tone(tint,sideLight(-x)));
    flat(a,b,c,e,hi,tint);
}
inline void taper(Vec base, Vec top, float r0, float r1, float lo, float hi, Color tint,
                  int count = 8, bool cap = true) {
    for (int i = 0; i < count; ++i) {
        const Vec a = radial(i,count), b = radial(i+1,count);
        const Color shade = tone(tint,sideLight((a+b)*.5f));
        const Vector3 c = xyz(top+a*r1,hi);
        if (r1 <= .001f) {
            tri(xyz(base+a*r0,lo), xyz(base+b*r0,lo), c, shade);
        } else {
            const Vector3 d = xyz(top+b*r1,hi);
            quad(xyz(base+a*r0,lo), xyz(base+b*r0,lo), d, c, shade);
            if (cap) tri(xyz(top,hi), c, d, tint);
        }
    }
}
inline void drum(Vec p, float r0, float r1, float lo, float hi, Color tint, int count = 8) {
    taper(p,p,r0,r1,lo,hi,tint,count);
}

enum class Kind { Palm, Cypress, Orange, FlowerPot, Lantern, Signal, Bench, FruitCart, Bicycle, Fountain };
struct Prop {
    Kind kind{};
    Vec p{};
    Vec axis{1,0};
    unsigned key{};
    float scale{1};
    Color accent{enamel};
};
struct Scene {
    const View& v;
    std::vector<Prop> props;

    explicit Scene(const View& view) : v(view) { props.reserve(192); }
    bool visible(Vec p, float extra = 0) const {
        const float r = v.radius+extra;
        return lengthSq(p-v.focus) <= r*r;
    }
    bool close(Vec p) const { return lengthSq(p-v.focus) < 48.f*48.f; }
    Color shadow(float alpha = 65) const {
        return opacity(ink, alpha*(1.f-.54f*v.night-.22f*v.wet));
    }
    void place(Prop item) {
        if (visible(item.p, 9.f)) props.push_back(item);
    }
};

void mosaic(Vec p, float size, Color accent);
void gardens(Scene& scene, const City& city);
void propShadows(const Scene& scene);
void props(const Scene& scene);
void beyondCity(const Scene& scene);
void coastline(Scene& scene);
void seafront(const Scene& scene);

} // namespace safira::streets
