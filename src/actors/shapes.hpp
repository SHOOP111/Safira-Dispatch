#pragma once

#include "safira/actors.hpp"
#include <rlgl.h>

namespace safira::actors {

// In model space +X is forward, +Y is up and +Z points to the actor's right.
struct V {
    float x{}, y{}, z{};
    constexpr V operator+(V v) const { return {x + v.x, y + v.y, z + v.z}; }
    constexpr V operator-(V v) const { return {x - v.x, y - v.y, z - v.z}; }
    constexpr V operator*(float s) const { return {x*s, y*s, z*s}; }
};

constexpr float inner(V a, V b) { return a.x*b.x + a.y*b.y + a.z*b.z; }
constexpr V cross(V a, V b) {
    return {a.y*b.z - a.z*b.y, a.z*b.x - a.x*b.z, a.x*b.y - a.y*b.x};
}
inline V normalized(V v) { return v*(1.0f/std::sqrt(std::max(1e-12f, inner(v, v)))); }

struct Frame {
    V p{}, x{1, 0, 0}, y{0, 1, 0}, z{0, 0, 1};

    V at(V v) const { return p + x*v.x + y*v.y + z*v.z; }
    Frame moved(V v) const { return {at(v), x, y, z}; }
    Frame scaled(float s) const { return {p, x*s, y*s, z*s}; }
    Frame turn(float angle) const {
        const float c = std::cos(angle), s = std::sin(angle);
        return {p, x*c + z*s, y, z*c - x*s};
    }
    Frame pitch(float angle) const {
        const float c = std::cos(angle), s = std::sin(angle);
        return {p, x*c + y*s, y*c - x*s, z};
    }
    Frame lean(float angle) const {
        const float c = std::cos(angle), s = std::sin(angle);
        return {p, x, y*c + z*s, z*c - y*s};
    }
};

inline Frame pose(Vec pos, float yaw, float height) {
    return Frame{{pos.x, height, pos.y}}.turn(yaw);
}

constexpr Color paint(unsigned rgb, unsigned char alpha = 255) {
    return {static_cast<unsigned char>((rgb >> 16) & 255),
            static_cast<unsigned char>((rgb >> 8) & 255),
            static_cast<unsigned char>(rgb & 255), alpha};
}
inline unsigned char channel(float c) {
    return static_cast<unsigned char>(std::clamp(c, 0.0f, 255.0f));
}
inline Color mix(Color a, Color b, float t) {
    return {channel(a.r + (b.r - a.r)*t), channel(a.g + (b.g - a.g)*t),
            channel(a.b + (b.b - a.b)*t), channel(a.a + (b.a - a.a)*t)};
}
inline Color shade(Color c, V normal) {
    // Warm northwest sun with cool reflected light under the eaves and chassis.
    const V n = normalized(normal);
    const float light = -0.83f*n.x - 0.55f*n.z;
    const float k = 0.88f + 0.24f*n.y + light*(light < 0 ? 0.09f : 0.22f);
    const float bias = (1 - k)*22;
    return {channel(c.r*k - bias*0.28f), channel(c.g*k), channel(c.b*k + bias), c.a};
}

// All parts write directly to rlgl's triangle batch. Cull before calculating
// face colors and skip the matrix stack for each of the small moving parts.
inline V eye;
inline void color(Color c) { rlColor4ub(c.r, c.g, c.b, c.a); }
inline void vertex(V p) { rlVertex3f(p.x, p.y, p.z); }
inline void triangle(V a, V b, V c) { vertex(a); vertex(b); vertex(c); }

inline void face(V a, V b, V c, V d, Color col, bool lit = true) {
    const V n = cross(b - a, d - a);
    if (inner(n, eye - a) <= 0) return;
    color(lit ? shade(col, n) : col);
    triangle(a, b, c);
    triangle(a, c, d);
}

inline void block(const Frame& f, V center, V size, Color col, bool lit = true) {
    const V p = f.at(center - size*0.5f);
    const V dx = f.x*size.x, dy = f.y*size.y, dz = f.z*size.z;
    const V q = p + dx + dy + dz;
    face(p, p + dx, p + dx + dz, p + dz, col, lit);
    face(p, p + dy, p + dy + dx, p + dx, col, lit);
    face(p, p + dz, p + dz + dy, p + dy, col, lit);
    face(q, q - dz, q - dz - dx, q - dx, col, lit);
    face(q, q - dx, q - dx - dy, q - dy, col, lit);
    face(q, q - dy, q - dy - dz, q - dz, col, lit);
}

// A chamfered outline, beginning at the front left and winding clockwise
// when viewed from above. Bevel is the fraction cut off each half edge.
using Ring = std::array<V, 8>;
inline Ring ring(const Frame& f, V center, float rx, float rz, float bevel = 0.58f) {
    const V p = f.at(center);
    const V x = f.x*rx, z = f.z*rz, u = x*(1 - bevel), v = z*(1 - bevel);
    return {p + x - v, p + x + v, p + u + z, p - u + z,
            p - x + v, p - x - v, p - u - z, p + u - z};
}

inline void cap(const Ring& rim, Color col, bool lit = true) {
    const V n = cross(rim[2] - rim[0], rim[1] - rim[0]);
    if (inner(n, eye - rim[0]) <= 0) return;
    color(lit ? shade(col, n) : col);
    for (int i = 1; i < 7; ++i) triangle(rim[0], rim[i + 1], rim[i]);
}
// The camera can see the underside of a raised hand or a turned wheel
// when orbiting in photo mode. Reverse the winding only for the lower rim.
inline void underside(const Ring& rim, Color col) {
    const V n = cross(rim[1] - rim[0], rim[2] - rim[0]);
    if (inner(n, eye - rim[0]) <= 0) return;
    color(shade(col, n));
    for (int i = 1; i < 7; ++i) triangle(rim[0], rim[i], rim[i + 1]);
}
inline void band(const Ring& lower, const Ring& upper, Color col, bool closed = false) {
    for (int i = 0; i < 8; ++i) {
        const int j = (i + 1) % 8;
        face(lower[i], upper[i], upper[j], lower[j], col);
    }
    if (closed) cap(upper, col);
}
inline void bevelBox(const Frame& f, V center, V size, Color col, float bevel = 0.40f) {
    const V h = size*0.5f, dy{0, h.y, 0};
    const Ring base = ring(f, center - dy, h.x, h.z, bevel);
    band(base, ring(f, center + dy, h.x, h.z, bevel), col, true);
    underside(base, col);
}

// A trim strip on a sloped glass or fabric panel, with the same winding
// as the original panel. u and v are fractions along its base and height.
inline void patch(V a, V b, V c, V d, float u0, float u1, float v0, float v1,
                  Color col, float offset = 0.006f) {
    const V lift = normalized(cross(b - a, d - a))*offset;
    const auto at = [&](float u, float v) {
        return a + (b - a)*v + (d - a + (c - d - (b - a))*v)*u + lift;
    };
    face(at(u0, v0), at(u0, v1), at(u1, v1), at(u1, v0), col);
}

void person(const View&, Vec, Vec, float yaw, float stride, unsigned style, bool courier);
void vehicle(const View&, const Car&, const Player* driver);

} // namespace safira::actors
