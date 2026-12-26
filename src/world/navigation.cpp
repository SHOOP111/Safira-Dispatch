#include "safira/world.hpp"

#include <limits>

namespace safira {
namespace {

constexpr float separation = 0.001f;

int blockAt(float v) {
    return static_cast<int>(std::clamp((v - margin) / pitch, 0.0f, static_cast<float>(blocks - 1)));
}

Vec nearest(Rect box, Vec p) {
    return {std::clamp(p.x, box.x, box.x + box.w), std::clamp(p.y, box.y, box.y + box.h)};
}

// Building footprints never straddle a road. A sweep needs only the range
// of contiguous lots between its first and last column on each touched row.
template<class Visit>
bool anyFootprint(const City& city, Vec a, Vec b, float pad, Visit visit) {
    const float x0 = std::min(a.x, b.x) - pad, x1 = std::max(a.x, b.x) + pad;
    const float y0 = std::min(a.y, b.y) - pad, y1 = std::max(a.y, b.y) + pad;
    auto scan = [&](int first, int last) {
        for (int i = first; i < last; ++i) {
            const Rect box = city.buildings[i].box;
            if (box.x <= x1 && box.y <= y1 && box.x + box.w >= x0 && box.y + box.h >= y0
                && visit(box)) return true;
        }
        return false;
    };
    // A custom/unindexed city can still be used for small independent scenes.
    if (city.blockBegin.back() != static_cast<int>(city.buildings.size()))
        return scan(0, static_cast<int>(city.buildings.size()));
    const int left = blockAt(x0), rightEdge = blockAt(x1) + 1, bottom = blockAt(y1);
    for (int y = blockAt(y0); y <= bottom; ++y) {
        if (scan(city.blockBegin[blocks * y + left], city.blockBegin[blocks * y + rightEdge]))
            return true;
    }
    return false;
}

bool overlaps(Vec p, Rect box, float radius) {
    const Vec d = p - nearest(box, p);
    return lengthSq(d) < radius * radius || (d.x == 0 && d.y == 0);
}

struct Contact {
    float time{1};
    Vec normal{};

    void consider(float t, Vec n) {
        if (t >= 0 && t < time) {
            time = t;
            normal = n;
        }
    }
};

// A circle against a rectangle is a point against four offset faces and
// four round corners. Test the full displacement, even on a long frame.
Contact sweep(const City& city, Vec p, Vec d, float r) {
    Contact hit;
    if (d.x < 0) hit.consider((r - p.x) / d.x, {1, 0});
    if (d.x > 0) hit.consider((extent - r - p.x) / d.x, {-1, 0});
    if (d.y < 0) hit.consider((r - p.y) / d.y, {0, 1});
    if (d.y > 0) hit.consider((extent - r - p.y) / d.y, {0, -1});

    const double speed2 = double(d.x) * d.x + double(d.y) * d.y;
    if (speed2 == 0) return hit;
    auto corner = [&](float x, float y) {
        const double dx = double(p.x) - x, dy = double(p.y) - y;
        const double inward = -(dx * d.x + dy * d.y);
        if (inward <= 0) return;
        const double c = dx * dx + dy * dy - double(r) * r;
        const double discriminant = inward * inward - speed2 * c;
        if (discriminant <= 0) return;
        // Rationalized first root avoids cancellation near a touching start.
        const double t = std::max(0.0, c) / (inward + std::sqrt(discriminant));
        if (t < hit.time) {
            const Vec normal{static_cast<float>(dx + d.x * t), static_cast<float>(dy + d.y * t)};
            hit.consider(static_cast<float>(t), unit(normal));
        }
    };

    anyFootprint(city, p, p + d * hit.time, r, [&](Rect b) {
        const float x1 = b.x + b.w, y1 = b.y + b.h;
        if (d.x != 0) {
            const float face = d.x > 0 ? b.x - r : x1 + r;
            const float t = (face - p.x) / d.x, y = p.y + d.y * t;
            if (y >= b.y && y <= y1) hit.consider(t, {d.x > 0 ? -1.0f : 1.0f, 0});
        }
        if (d.y != 0) {
            const float face = d.y > 0 ? b.y - r : y1 + r;
            const float t = (face - p.y) / d.y, x = p.x + d.x * t;
            if (x >= b.x && x <= x1) hit.consider(t, {0, d.y > 0 ? -1.0f : 1.0f});
        }
        if (r > 0) {
            corner(b.x, b.y);
            corner(x1, b.y);
            corner(b.x, y1);
            corner(x1, y1);
        }
        return hit.time == 0;
    });
    return hit;
}

Vec repairStart(const City& city, Vec p, float r) {
    auto bound = [r](Vec v) {
        return Vec{std::clamp(v.x, r, extent - r), std::clamp(v.y, r, extent - r)};
    };
    p = bound(p);
    // A body pushed against a wall by another moving body may start clipped.
    for (int i = 0; i < 6; ++i) {
        const bool corrected = anyFootprint(city, p, p, r, [&](Rect box) {
            if (!overlaps(p, box, r)) return false;
            const Vec edge = nearest(box, p);
            const Vec away = unit(p - edge);
            if (lengthSq(away) > 0) {
                p = edge + away * (r + separation);
            } else {
                const Vec delta = p - box.center();
                if (box.w * 0.5f - std::abs(delta.x) < box.h * 0.5f - std::abs(delta.y))
                    p.x = delta.x < 0 ? box.x - r - separation : box.x + box.w + r + separation;
                else
                    p.y = delta.y < 0 ? box.y - r - separation : box.y + box.h + r + separation;
            }
            p = bound(p);
            return true;
        });
        if (!corrected) break;
    }
    return p;
}

} // namespace

bool clear(const City& city, Vec p, float radius) {
    if (!(radius >= 0 && p.x >= radius && p.y >= radius
          && p.x <= extent - radius && p.y <= extent - radius)) return false;
    return !anyFootprint(city, p, p, radius, [&](Rect b) { return overlaps(p, b, radius); });
}

Vec slide(const City& city, Vec from, Vec displacement, float radius) {
    if (!(radius >= 0 && radius <= extent * 0.5f)) return from;
    Vec p = repairStart(city, from, radius);
    Vec d = displacement;
    for (int i = 0; i < 6 && lengthSq(d) > 1e-12f; ++i) {
        const Contact hit = sweep(city, p, d, radius);
        Vec next = p + d * hit.time + hit.normal * separation;
        if (!clear(city, next, radius)) {
            // Two faces may be touched together. Back off along the approach
            // if separating from the first alone would touch the other.
            next = p + d * std::max(0.0f, hit.time - separation / length(d));
            if (!clear(city, next, radius)) break;
        }
        p = next;
        if (hit.time == 1) break;
        d *= 1 - hit.time;
        d -= hit.normal * dot(d, hit.normal);
    }
    return p;
}

namespace {

struct Access {
    Vec via{}, street{};
    bool horizontal{};
    float length{std::numeric_limits<float>::infinity()};
};

using Gates = std::array<Access, 4>;

// Most endpoints are on a road or in a doorway. For alley starts, look
// down each passage and retain the shortest approach to each bordering road.
Gates approaches(const City& city, Vec p, float radius) {
    Gates gates{};
    const int col = blockAt(p.x), row = blockAt(p.y);
    const Rect area{grid(col), grid(row), pitch, pitch};
    bool found = false;
    auto tryFrom = [&](Vec via) {
        const Vec q = nearest(area, via);
        const Vec points[] = {{q.x, grid(row)}, {q.x, grid(row + 1)},
                              {grid(col), q.y}, {grid(col + 1), q.y}};
        for (int i = 0; i < 4; ++i) {
            const float cost = distance(p, via) + distance(via, points[i]);
            if (cost >= gates[i].length || sweep(city, via, points[i] - via, radius).time < 1)
                continue;
            gates[i] = {via, points[i], i < 2, cost};
            found = true;
        }
    };
    tryFrom(p);
    if (found) return gates;

    // A body tucked around a rounded corner can see the junction of two
    // alleys even when every straight exit brushes a wall. Step into that
    // junction first, using the same clearance as the rest of the journey.
    const float gap = radius + 0.05f;
    anyFootprint(city, {area.x, area.y}, {area.x + pitch, area.y + pitch}, 0, [&](Rect box) {
        for (float x : {box.x - gap, box.x + box.w + gap}) {
            for (float y : {box.y - gap, box.y + box.h + gap}) {
                const Vec bend{x, y};
                if (clear(city, bend, radius) && sweep(city, p, bend - p, radius).time == 1)
                    tryFrom(bend);
            }
        }
        return false;
    });
    return gates;
}

// Compare the two cross streets bracketing the destination. One attains
// the minimum of |from-x| + |to-x|. Prefer the one closer to the destination
// so recalculation while moving does not keep shifting the suggested turn.
float crossStreet(float from, float to) {
    const float lo = grid(blockAt(to)), hi = lo + pitch;
    const float left = std::abs(from - lo) + (to - lo);
    const float rightCost = std::abs(from - hi) + (hi - to);
    if (left == rightCost) return to - lo <= hi - to ? lo : hi;
    return left < rightCost ? lo : hi;
}

// All streets are through streets. Perpendicular streets intersect directly.
// Parallel streets need one intervening street at most.
std::array<Vec, 2> bends(Access a, Access b) {
    const Vec p = a.street, q = b.street;
    if (a.horizontal != b.horizontal) {
        const Vec crossing = a.horizontal ? Vec{q.x, p.y} : Vec{p.x, q.y};
        return {crossing, crossing};
    }
    if (a.horizontal) {
        if (p.y == q.y) return {p, q};
        const float x = crossStreet(p.x, q.x);
        return {Vec{x, p.y}, Vec{x, q.y}};
    }
    if (p.x == q.x) return {p, q};
    const float y = crossStreet(p.y, q.y);
    return {Vec{p.x, y}, Vec{q.x, y}};
}

void append(std::vector<Vec>& line, Vec p) {
    if (!line.empty() && line.back().x == p.x && line.back().y == p.y) return;
    if (line.size() >= 2) {
        const Vec a = line[line.size() - 2], b = line.back();
        if ((a.x == b.x && b.x == p.x) || (a.y == b.y && b.y == p.y)) {
            line.back() = p;
            if (a.x == p.x && a.y == p.y) line.pop_back();
            return;
        }
    }
    line.push_back(p);
}

} // namespace

std::vector<Vec> route(const City& city, Vec from, Vec to) {
    float radius = 1.5f;
    if (!clear(city, from, radius) || !clear(city, to, radius)) {
        radius = 0.35f;
        if (!clear(city, from, radius) || !clear(city, to, radius)) {
            radius = 0;
            if (!clear(city, from, radius) || !clear(city, to, radius)) return {};
        }
    }
    if (from.x == to.x && from.y == to.y) return {from};
    // Allow a short, visible final crossing or a cut through a public square.
    if (distance(from, to) <= pitch && sweep(city, from, to - from, radius).time == 1)
        return {from, to};

    const Gates starts = approaches(city, from, radius), ends = approaches(city, to, radius);
    std::vector<Vec> result;
    result.reserve(8);
    float best = std::numeric_limits<float>::infinity();
    for (const Access& a : starts) {
        for (const Access& b : ends) {
            // Walking a long way across a parcel is slower than following
            // the road. This also keeps navigation on asphalt between stops.
            const float access = 2.0f * (a.length + b.length);
            if (access >= best) continue;
            const auto [first, last] = bends(a, b);
            const float cost = access + distance(a.street, first)
                               + distance(first, last) + distance(last, b.street);
            if (cost >= best) continue;
            best = cost;
            result.clear();
            for (Vec point : {from, a.via, a.street, first, last, b.street, b.via, to})
                append(result, point);
        }
    }
    return result;
}

} // namespace safira
