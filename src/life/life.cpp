#include "safira/life.hpp"
#include "safira/drive.hpp"

namespace safira {
namespace {

constexpr float green = 15.5f, amber = 2.2f, phase = 19.5f;

// Adjacent lights are staggered so a driver at ~34 km/h can catch several greens.
float lightClock(int column, int row, bool eastWest, float seconds) {
    const float time = seconds - 6.0f * column - 5.0f * row + (eastWest ? 0.0f : phase);
    const float t = std::fmod(time, 2 * phase);
    return t < 0 ? t + 2 * phase : t;
}

constexpr Vec axes[] = {{1, 0}, {0, 1}, {-1, 0}, {0, -1}};
constexpr int opposite(int h) { return (h + 2) % 4; }
constexpr int forward(int h, int turn) { return (h + turn + 4) % 4; }
constexpr int nearest(float x) {
    return std::clamp(static_cast<int>((x - margin) / pitch + 0.5f), 0, blocks);
}
constexpr bool connects(int col, int row, int h) {
    return col + axes[h].x >= 0 && col + axes[h].x <= blocks &&
           row + axes[h].y >= 0 && row + axes[h].y <= blocks;
}

// Random choices depend only on the actor and the trip, never the frame rate
// or the order in which nearby actors are visited.
unsigned mix(unsigned value) {
    value ^= value >> 16;
    value *= 0x7feb352du;
    value ^= value >> 15;
    value *= 0x846ca68bu;
    return value ^ (value >> 16);
}

float fraction(unsigned seed) {
    return static_cast<float>(mix(seed) >> 8) / 16777216.0f;
}

Vec destination(const City& city, unsigned seed, float seconds) {
    // Stagger the start and end of shifts. A few residents always stay local.
    const int minute = (990 + static_cast<int>(seconds) + static_cast<int>(seed % 61) - 30) % 1440;
    constexpr Site morning[] = {Site::Bakery, Site::School, Site::Station, Site::Garden};
    constexpr Site work[] = {Site::Warehouse, Site::Printshop, Site::Council, Site::Clinic,
                             Site::Workshop, Site::Library, Site::Archive, Site::Depot};
    constexpr Site evening[] = {Site::Souk, Site::TeaHouse, Site::Mosque, Site::Pier,
                                Site::Fountain, Site::Stadium, Site::Orchard, Site::Garden};
    if (seed % 3 != 0) {
        const unsigned choice = mix(seed);
        if (minute >= 360 && minute < 540) return city.at(morning[choice % 4]).pos;
        if (minute >= 540 && minute < 1020) return city.at(work[choice % 8]).pos;
        if (minute >= 1020 && minute < 1320) return city.at(evening[choice % 8]).pos;
        if (seed % 5 == 0) return city.at(Site::Terminal).pos;
    }
    return {grid(static_cast<int>(mix(seed + 7) % blocks)) + pitch / 2,
            grid(static_cast<int>(mix(seed + 8) % blocks)) + pitch / 2};
}

// Fixed city grid for local queries. One link per object, no per-cell allocations.
struct Neighbors {
    static constexpr int cells = 2 * blocks + 2;
    std::array<int, cells * cells> head;
    std::vector<int> next;

    static int cell(float x) {
        return std::clamp(static_cast<int>(x / (pitch / 2)), 0, cells - 1);
    }

    template<class T>
    explicit Neighbors(const std::vector<T>& objects) : next(objects.size()) {
        head.fill(-1);
        for (int i = 0; i < static_cast<int>(objects.size()); ++i) {
            const Vec p = objects[i].pos;
            int& first = head[cell(p.y) * cells + cell(p.x)];
            next[i] = first;
            first = i;
        }
    }

    template<class Action>
    void around(Vec p, float radius, Action visit) const {
        const int rightmost = cell(p.x + radius), bottom = cell(p.y + radius);
        for (int y = cell(p.y - radius); y <= bottom; ++y)
            for (int x = cell(p.x - radius); x <= rightmost; ++x)
                for (int i = head[y * cells + x]; i != -1; i = next[i]) visit(i);
    }
};

// Each arm of a junction has a zebra crossing. A vehicle needs its entry and
// exit crossings clear. Two opposing streams can share a green unless one turns left.
struct Junction {
    unsigned vehicles{}, walkers{}, blocked{};
    std::array<int, 4> back = {-1, -1, -1, -1};
};
using Junctions = std::array<Junction, (blocks + 1) * (blocks + 1)>;
constexpr int index(int col, int row) { return row * (blocks + 1) + col; }

unsigned arms(const Driver& d) {
    return (1u << opposite(d.heading)) | (1u << forward(d.heading, d.turn));
}

void reserve(Junction& junction, const Driver& d) {
    junction.vehicles |= arms(d);
    junction.blocked |= d.turn < 0 ? 15u : 15u ^ (1u << opposite(d.heading));
}

constexpr float lane = 2.05f, tangent = 6.7f, release = 13.5f;
constexpr float arcLength(int turn) {
    return turn == 0 ? 2 * tangent : (tangent - turn * lane) * pi * 0.5f;
}

// Progress is distance along the lane, zero at the projected intersection.
// A quarter circle joins the two tangent points without any change in speed.
void place(Car& car, const Driver& d, float speed, float dt) {
    const Vec center{grid(d.column), grid(d.row)};
    Vec dir = axes[d.heading];
    float bend = 0;
    const float along = d.progress + tangent;
    if (d.turn == 0 || along < 0) {
        car.pos = center + dir * d.progress + right(dir) * lane;
    } else if (along >= arcLength(d.turn)) {
        dir = axes[forward(d.heading, d.turn)];
        car.pos = center + dir * (tangent + along - arcLength(d.turn)) + right(dir) * lane;
    } else {
        const float radius = tangent - d.turn * lane;
        const Vec pivot = center - dir * tangent + right(dir) * (d.turn * tangent);
        const float angle = d.turn * along / radius;
        dir = dir * std::cos(angle) + right(dir) * std::sin(angle);
        car.pos = pivot - right(dir) * (d.turn * radius);
        bend = d.turn / radius;
    }
    car.vel = dir * speed;
    car.yaw = std::atan2(dir.y, dir.x);
    car.steer = 4.1f * bend;
    car.roll += (-0.011f * speed * speed * bend - car.roll) * std::min(1.0f, 7 * dt);
    car.wheel = std::fmod(car.wheel + speed * dt / 0.33f, 2 * pi);
}

int chooseTurn(const City& city, const Driver& d, unsigned id, float seconds) {
    const Vec goal = destination(city, mix(id + 41), seconds) - Vec{grid(d.column), grid(d.row)};
    float best = -1;
    int choice = 0;
    for (int turn = -1; turn <= 1; ++turn) {
        const int h = forward(d.heading, turn);
        if (!connects(d.column, d.row, h)) continue;
        const float score = fraction(id * 53 + d.trip * 13 + turn) +
                            (turn == 0 ? 0.27f : 0.0f) + (dot(goal, axes[h]) > 0 ? 0.22f : 0.0f);
        if (score > best) { best = score; choice = turn; }
    }
    return choice;
}

struct Plan {
    int ahead{-1};
    float speed{};
};

// Link each lane from its tail to the first car at the stop line. The lane
// lists are also used to check downstream queue space before allowing entry.
void queueCars(const Life& life, Junctions& junctions, std::vector<Plan>& plans) {
    for (int i = 0; i < static_cast<int>(plans.size()); ++i) {
        const auto& d = life.drivers[i];
        auto& junction = junctions[index(d.column, d.row)];
        if (d.committed) reserve(junction, d);
        int* slot = &junction.back[d.heading];
        while (*slot != -1 && life.drivers[*slot].progress < d.progress)
            slot = &plans[*slot].ahead;
        plans[i].ahead = *slot;
        *slot = i;
    }
}

void planTraffic(Life& life, const Player& player, const std::vector<Car>& cars,
                 const Neighbors& nearbyCars, Junctions& junctions, std::vector<Plan>& plans,
                 float seconds, float dt, bool horn) {
    for (int i = 0; i < static_cast<int>(plans.size()); ++i) {
        Driver& d = life.drivers[i];
        Car& car = life.traffic[i];
        const auto& body = carSpec(car.model);
        const float speed = length(car.vel);
        float target = d.cruise;
        float room = pitch;
        auto stop = [&](float gap) {
            const float space = std::max(0.0f, gap);
            target = std::min(target, std::sqrt(9.0f * space));
            room = std::min(room, space);
        };
        auto follow = [&](int id, float distanceAlong) {
            const Car& leader = life.traffic[id];
            const float gap = distanceAlong - (body.length + carSpec(leader.model).length) / 2 - 1.25f;
            const float safe = length(leader.vel) + (gap - 0.75f * speed) * 0.95f;
            target = std::min(target, std::max(0.0f, safe));
            room = std::min(room, std::max(0.0f, gap));
        };

        const int out = forward(d.heading, d.turn);
        const int exitCol = d.column + static_cast<int>(axes[out].x);
        const int exitRow = d.row + static_cast<int>(axes[out].y);
        const int tail = junctions[index(exitCol, exitRow)].back[out];
        const float exitSpace = tail == -1 ? pitch : pitch + life.drivers[tail].progress;
        const float exitProgress = d.progress + 2 * tangent - arcLength(d.turn);
        if (!d.committed) {
            auto& junction = junctions[index(d.column, d.row)];
            const int leader = plans[i].ahead;
            if (leader != -1) follow(leader, life.drivers[leader].progress - d.progress);

            const float gap = -d.progress - 9.95f - 0.5f * body.length;
            const float light = lightClock(d.column, d.row, d.heading % 2 == 0, seconds);
            // At amber continue only if a normal braking manoeuvre is no longer possible.
            const bool signal = light < green || (light < green + amber && gap < speed * speed / 9);
            const bool conflicts = d.turn < 0 ? junction.blocked != 0 :
                                   (junction.blocked & (1u << d.heading)) != 0;
            if (!signal || leader != -1 || conflicts || (junction.walkers & arms(d)) ||
                exitSpace < release + 7.5f) {
                stop(gap);
            } else if (gap < 3.0f) {
                d.committed = true;
                reserve(junction, d);
            }
        }
        if (d.committed && tail != -1) follow(tail, exitSpace - exitProgress);
        if (d.turn && exitProgress < tangent) {
            const float cornerSpeed = d.turn > 0 ? 4.6f : 6.1f;
            target = std::min(target, std::sqrt(cornerSpeed * cornerSpeed +
                                                 6 * std::max(0.0f, -tangent - d.progress)));
        }

        const Vec dir = direction(car.yaw);
        auto obstacle = [&](Vec offset, float front, float side) {
            const float ahead = dot(offset, dir);
            if (ahead > 0 && std::abs(dot(offset, right(dir))) < side + body.width / 2 + 0.25f)
                stop(ahead - front - body.length / 2 - 1.0f);
        };
        // Curbside cars are normally outside the lane. The courier can leave a
        // vehicle at any angle, so use its projected dimensions on both axes.
        nearbyCars.around(car.pos, 22, [&](int j) {
            const Car& parked = cars[j];
            const Vec delta = parked.pos - car.pos;
            if (lengthSq(delta) > 22 * 22) return;
            const Vec axis = direction(parked.yaw);
            const auto& size = carSpec(parked.model);
            const float x = std::abs(dot(axis, dir)), y = std::abs(dot(axis, right(dir)));
            obstacle(delta, (size.length * x + size.width * y) / 2,
                            (size.width * x + size.length * y) / 2);
        });
        const Vec delta = player.pos - car.pos;
        if (player.car < 0) obstacle(delta, 0.45f, 0.55f);
        if (horn && lengthSq(delta) < 14 * 14 && dot(delta, dir) > 0) d.wait = 0.85f;
        if (d.wait > 0) {
            d.wait = std::max(0.0f, d.wait - dt);
            target = std::min(target, 2.5f);
        }
        const float accel = car.model == Model::Van ? 2.0f : 2.8f;
        const float next = speed + std::clamp(target - speed, -6.5f * dt, accel * dt);
        plans[i].speed = std::min(next, room / dt);
        car.braking = plans[i].speed < speed - 0.01f || plans[i].speed < 0.15f;
    }
}

void advanceCars(const City& city, Life& life, const std::vector<Plan>& plans, float seconds, float dt) {
    for (int i = 0; i < static_cast<int>(plans.size()); ++i) {
        Driver& d = life.drivers[i];
        d.progress += plans[i].speed * dt;
        const float outgoing = d.progress + 2 * tangent - arcLength(d.turn);
        if (d.committed && outgoing >= release) {
            d.heading = forward(d.heading, d.turn);
            d.column += static_cast<int>(axes[d.heading].x);
            d.row += static_cast<int>(axes[d.heading].y);
            d.progress = outgoing - pitch;
            d.committed = false;
            ++d.trip;
            d.turn = chooseTurn(city, d, i, seconds);
        }
        place(life.traffic[i], d, plans[i].speed, dt);
    }
}

constexpr float walkOffset = 8.2f, track = 0.38f;
constexpr float zebra = 2 * walkOffset, sidewalk = pitch - zebra;

unsigned crossingArm(Vec point, Vec center, int heading) {
    if (heading % 2 == 0) return 1u << (point.y > center.y ? 1 : 3);
    return 1u << (point.x > center.x ? 0 : 2);
}

// Each sidewalk corner has two continuations around the block and two
// crosswalks. Residents prefer their destination but also take side streets.
void nextWalk(const City& city, Ped& p, Walker& w, Junctions& junctions, float seconds) {
    const int col = nearest(w.target.x), row = nearest(w.target.y);
    const Vec center{grid(col), grid(row)};
    const Vec corner = center + Vec{w.target.x > center.x ? walkOffset : -walkOffset,
                                     w.target.y > center.y ? walkOffset : -walkOffset};
    auto& junction = junctions[index(col, row)];
    const unsigned seed = mix(p.style + 157u);
    const Vec goal = destination(city, seed, seconds) - corner;
    float best = -10;
    int heading = 0;
    for (int h = 0; h < 4; ++h) {
        const bool cross = dot(axes[h], corner - center) < 0;
        if (!cross && !connects(col, row, h)) continue;
        const float score = fraction(seed + w.trip * 19 + h) + (dot(goal, axes[h]) > 0 ? 0.35f : 0.0f)
                            - (cross ? 0.22f : 0.0f) - (h == opposite(w.heading) ? 2.0f : 0.0f);
        if (score > best) { best = score; heading = h; }
    }

    const bool crossing = dot(axes[heading], corner - center) < 0;
    if (crossing) {
        const unsigned arm = crossingArm(corner, center, heading);
        const float t = lightClock(col, row, heading % 2 == 0, seconds);
        if (t > green - 9.8f || (junction.vehicles & arm)) {
            w.pause = 0.25f;
            return;
        }
        junction.walkers |= arm;
    }
    w.heading = heading;
    w.crossing = crossing;
    w.target = corner + axes[heading] * (crossing ? zebra : sidewalk) + right(axes[heading]) * track;
    ++w.trip;
}

bool nearCar(Vec p, const Car& car) {
    const Vec delta = p - car.pos;
    if (lengthSq(delta) > 16) return false;
    const Vec axis = direction(car.yaw);
    const auto& size = carSpec(car.model);
    return std::abs(dot(axis, delta)) < size.length / 2 + 0.52f &&
           std::abs(dot(right(axis), delta)) < size.width / 2 + 0.52f;
}

bool spaceToSpawn(const Car& candidate, const Player& player, const std::vector<Car>& cars) {
    if (nearCar(player.pos, candidate)) return false;
    const Vec dir = direction(candidate.yaw);
    const auto& body = carSpec(candidate.model);
    for (const Car& other : cars) {
        const Vec delta = other.pos - candidate.pos;
        if (lengthSq(delta) > 7 * 7) continue;
        const Vec axis = direction(other.yaw);
        const auto& size = carSpec(other.model);
        const float x = std::abs(dot(axis, dir)), y = std::abs(dot(axis, right(dir)));
        if (std::abs(dot(delta, dir)) < (body.length + size.length * x + size.width * y) / 2 + 0.35f &&
            std::abs(dot(delta, right(dir))) < (body.width + size.width * x + size.length * y) / 2 + 0.35f)
            return false;
    }
    return true;
}

void walk(const City& city, Life& life, const Player& player, const std::vector<Car>& cars,
          const Neighbors& nearbyCars, Junctions& junctions, float seconds, float dt, bool horn) {
    const Neighbors neighbors(life.people);
    for (int i = 0; i < static_cast<int>(life.people.size()); ++i) {
        Ped& p = life.people[i];
        Walker& w = life.walkers[i];
        w.attention = std::max(0.0f, w.attention - dt);
        w.pause = std::max(0.0f, w.pause - dt);
        if (horn && lengthSq(p.pos - player.pos) < 13 * 13)
            w.attention = 0.75f + fraction(p.style) * 0.65f;

        if (dot(axes[w.heading], w.target - p.pos) < 0.03f) {
            w.crossing = false;
            if (w.pause <= 0) nextWalk(city, p, w, junctions, seconds);
        }
        if (w.crossing) {
            const int col = nearest(w.target.x), row = nearest(w.target.y);
            junctions[index(col, row)].walkers |= crossingArm(w.target, {grid(col), grid(row)}, w.heading);
        }

        const Vec dir = axes[w.heading], side = right(dir);
        const float remaining = dot(dir, w.target - p.pos);
        float pace = w.crossing ? std::max(1.75f, w.pace) : w.pace;
        if (w.attention > 0) pace *= w.crossing ? 1.45f : 0.23f;
        const float toPath = dot(w.target - p.pos, side);
        float offset = 0;
        auto avoid = [&](Vec other, float buffer) {
            const Vec delta = other - p.pos;
            const float ahead = dot(dir, delta), across = dot(side, delta);
            const float fromPath = across - toPath;
            if (ahead < -0.6f || ahead > 1.8f || std::abs(fromPath) > buffer) return;
            // Walkers keep right. Use the spare width on the left to pass
            // someone stopped directly on the walking line.
            const float detour = fromPath + (fromPath < -0.35f ? buffer : -buffer);
            if (std::abs(detour) > std::abs(offset)) offset = detour;
            if (ahead > 0 && ahead < 1 && std::abs(across) < 0.72f)
                pace = std::min(pace, std::max(0.0f, 2.5f * (ahead - 0.75f)));
        };
        neighbors.around(p.pos, 2.5f, [&](int j) {
            if (j != i) avoid(life.people[j].pos, 0.76f);
        });
        if (player.car < 0) avoid(player.pos, 1.0f);

        const float step = std::clamp(remaining, 0.0f, pace * dt);
        const float lateral = toPath + std::clamp(offset, -1.16f, 0.45f);
        Vec move = dir * step + side * std::clamp(lateral, -1.3f * dt, 1.3f * dt);
        if (w.pause > 0) move = {};
        bool blocked = false;
        nearbyCars.around(p.pos, 4.5f, [&](int j) {
            if (nearCar(p.pos + move, cars[j])) blocked = true;
        });
        if (blocked) {
            // A car left across the path sends the walker back along the
            // current link. If already crossing, retain the crossing until clear.
            if (w.pause <= 0) {
                w.target -= dir * (w.crossing ? zebra : sidewalk) + side * (2 * track);
                w.heading = opposite(w.heading);
                w.pause = 0.45f;
            }
            move = {};
        }
        p.pos += move;
        p.vel = move / dt;
        p.stride = std::fmod(p.stride + length(move) * (2 * pi / 1.6f), 2 * pi);

        // Pause at shopfronts, then resume the original route. Check the
        // midpoint only on the frame it is passed, so a pause cannot retrigger.
        if (!w.crossing && remaining > sidewalk / 2 && remaining - dot(move, dir) <= sidewalk / 2) {
            const float visit = fraction(p.style + 101 * w.trip);
            if (visit < 0.23f) w.pause = 1.8f + 22.0f * visit;
        }
        Vec facing = dir;
        if (w.pause > 0 && remaining > 2) {
            const Vec center{grid(nearest(p.pos.x)), grid(nearest(p.pos.y))};
            facing = dot(p.pos - center, side) > 0 ? side : -side;
        }
        if (w.attention > 0 && !w.crossing) facing = player.pos - p.pos;
        const float angle = std::atan2(facing.y, facing.x);
        p.yaw += std::clamp(std::remainder(angle - p.yaw, 2 * pi), -7 * dt, 7 * dt);
    }
}

} // namespace

bool greenLight(int column, int row, bool eastWest, float seconds) {
    return lightClock(column, row, eastWest, seconds) < green;
}

bool amberLight(int column, int row, bool eastWest, float seconds) {
    const float t = lightClock(column, row, eastWest, seconds);
    return t >= green && t < green + amber;
}

void populate(const City& city, Life& life) {
    populate(city, life, {}, {});
}

void populate(const City& city, Life& life, const Player& player, const std::vector<Car>& cars) {
    life = {};
    for (int row = 0; row <= blocks; ++row) {
        for (int col = 0; col <= blocks; ++col) {
            for (int axis = 0; axis < 2; ++axis) {
                if (!connects(col, row, axis)) continue;
                const Vec mid = Vec{grid(col), grid(row)} + axes[axis] * (pitch / 2);
                const District district = districtAt(mid);
                const bool busy = district == District::Civic || district == District::Market ||
                                  district == District::Medina;
                const unsigned link = mix(1 + index(col, row) * 2 + axis);
                const int first = static_cast<int>(link % 2);
                for (int side = 0; side < 2; ++side) {
                    const int h = axis + side * 2;
                    const unsigned seed = mix(link + side);
                    const Vec dir = axes[h];
                    const Vec end = mid + dir * (pitch / 2);
                    const float chance = side == first ? (busy ? 1.0f : 0.60f) :
                                                        (busy ? 0.26f : 0.036f);
                    if (fraction(seed) < chance) {
                        Driver d;
                        d.column = nearest(end.x);
                        d.row = nearest(end.y);
                        d.heading = h;
                        d.progress = -22.0f - 19.0f * fraction(seed + 1);
                        d.cruise = 7.5f + 4 * fraction(seed + 2);
                        d.turn = chooseTurn(city, d, static_cast<unsigned>(life.traffic.size()), 0);
                        Car car;
                        car.parked = false;
                        car.model = static_cast<Model>(mix(seed + 3) % static_cast<int>(Model::Count));
                        car.paint = static_cast<int>(mix(seed + 4) % 8);
                        place(car, d, std::min(8.0f, d.cruise), 0);
                        if (spaceToSpawn(car, player, cars)) {
                            life.traffic.push_back(car);
                            life.drivers.push_back(d);
                        }
                    }

                    // Seed both sidewalks independently, with room at the
                    // block midpoint for a courier emerging from a doorway.
                    const Vec pavement = mid + right(dir) * walkOffset;
                    const int count = busy ? 1 + (fraction(seed + 5) < 0.28f) :
                                            (fraction(seed + 5) < 0.69f ? 1 : 0);
                    for (int k = 0; k < count; ++k) {
                        const unsigned person = mix(seed + 7 + k);
                        Walker w;
                        w.heading = person % 2 == 0 ? h : opposite(h);
                        w.pace = 1.05f + 0.88f * fraction(person + 1);
                        const Vec travel = axes[w.heading];
                        const Vec path = pavement + right(travel) * track;
                        w.target = path + travel * (sidewalk / 2);
                        const float sign = (seed + k) % 2 == 0 ? -1.0f : 1.0f;
                        Ped p;
                        p.pos = path + dir * (sign * (2.3f + fraction(person + 2) * 14));
                        if (lengthSq(p.pos - player.pos) < 1.0f ||
                            std::any_of(cars.begin(), cars.end(), [&](const Car& car) {
                                return nearCar(p.pos, car);
                            })) continue;
                        p.vel = travel * w.pace;
                        p.yaw = std::atan2(travel.y, travel.x);
                        p.stride = fraction(person + 3) * 2 * pi;
                        p.style = static_cast<int>(mix(person + 4) & 65535u);
                        life.people.push_back(p);
                        life.walkers.push_back(w);
                    }
                }
            }
        }
    }
}

void live(const City& city, Life& life, const Player& player, const std::vector<Car>& cars,
          float seconds, float dt, bool horn) {
    if (dt <= 0) return;
    const Neighbors nearbyCars(cars);
    Junctions junctions{};
    std::vector<Plan> plans(life.traffic.size());
    queueCars(life, junctions, plans);
    walk(city, life, player, cars, nearbyCars, junctions, seconds, dt, horn);
    planTraffic(life, player, cars, nearbyCars, junctions, plans, seconds, dt, horn);
    advanceCars(city, life, plans, seconds, dt);
}

} // namespace safira
