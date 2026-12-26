#include "safira/drive.hpp"

namespace safira {

std::vector<Car> parkCars(const City& city) {
    std::vector<Car> cars;
    // Slots along each block are 14 m apart, leaving intersections and crossings open.
    // Keep landmark cars first so their indices stay stable across save/load.
    auto park = [&](Vec centerline, bool vertical, int side) {
        Car car;
        car.pos = centerline + (vertical ? Vec{5.1f,0} : Vec{0,5.1f}) * static_cast<float>(side);
        car.yaw = vertical ? -side * (pi/2) : (side > 0 ? 0.0f : pi);
        for (const Car& other : cars)
            if (lengthSq(car.pos - other.pos) < 8*8) return;
        const int index = static_cast<int>(cars.size());
        car.model = static_cast<Model>(index % static_cast<int>(Model::Count));
        car.paint = (index*5 + index/static_cast<int>(Model::Count)) % 8;
        cars.push_back(car);
    };
    for (const Place& site : city.places) {
        const Vec p = site.pos;
        const float dx = std::remainder(p.x - margin, pitch);
        const float dy = std::remainder(p.y - margin, pitch);
        if (std::abs(dx) < std::abs(dy)) park({p.x - dx, p.y}, true, dx > 0 ? 1 : -1);
        else park({p.x, p.y - dy}, false, dy > 0 ? 1 : -1);
    }
    for (int street = 0; street <= blocks; ++street) {
        for (int block = 0; block < blocks; ++block) {
            if ((street + block*2) % 3 != 0) continue;
            const int seed = street*17 + block*7;
            const int side = seed % 2 == 0 ? 1 : -1;
            const float offset = static_cast<float>(1 + (seed/3) % 3) * (pitch/4);
            park({grid(block) + offset, grid(street)}, false, side);
            park({grid(street), grid(block + 1) - offset}, true, -side);
        }
    }
    return cars;
}

namespace {
constexpr float footRadius = 0.35f;
constexpr float exitSpeed = 2.0f;

float approach(float value, float target, float step) {
    return value + std::clamp(target - value, -step, step);
}

struct Box {
    Vec center, axis, half;

    float projection(Vec normal) const {
        return half.x*std::abs(dot(axis,normal)) + half.y*std::abs(dot(right(axis),normal));
    }
};

Box body(const Car& car) {
    const CarSpec& spec = carSpec(car.model);
    return {car.pos, direction(car.yaw), {spec.length/2, spec.width/2}};
}

struct Contact {
    Vec normal{}; // outward from obstacle towards the moving body
    float depth{};
    Vec velocity{};
    bool pedestrian{};

    void consider(Contact other) {
        if (other.depth > depth) *this = other;
    }
};

// The least overlap of the four face normals gives the shortest escape direction.
Contact intersect(const Box& a, const Box& b) {
    Contact best;
    for (Vec n : {a.axis, right(a.axis), b.axis, right(b.axis)}) {
        const float distanceAlong = dot(a.center - b.center, n);
        const float depth = a.projection(n) + b.projection(n) - std::abs(distanceAlong);
        if (depth <= 0) return {};
        if (best.depth == 0 || depth < best.depth)
            best = {distanceAlong < 0 ? -n : n, depth};
    }
    return best;
}

Contact intersect(Vec point, float radius, const Box& box) {
    const Vec side = right(box.axis);
    const float x = dot(point-box.center, box.axis);
    const float y = dot(point-box.center, side);
    const Vec nearest = box.center + box.axis*std::clamp(x, -box.half.x, box.half.x)
                                   + side*std::clamp(y, -box.half.y, box.half.y);
    const Vec delta = point - nearest;
    const float dist = length(delta);
    if (dist >= radius) return {};
    if (dist > 0.0001f) return {delta/dist, radius - dist};
    // An occupied point can start inside a car if traffic has just advanced.
    const float dx = box.half.x - std::abs(x);
    const float dy = box.half.y - std::abs(y);
    if (dx < dy) return {x < 0 ? -box.axis : box.axis, dx + radius};
    return {y < 0 ? -side : side, dy + radius};
}

struct Surroundings {
    const City& city;
    const std::vector<Car>& cars;
    const Life& life;

    Contact vehicleContact(const Car& car) const {
        const Box b = body(car);
        const float rx = b.projection({1,0}), ry = b.projection({0,1});
        Contact hit;
        hit.consider({{1,0}, rx - b.center.x});
        hit.consider({{-1,0}, b.center.x + rx - extent});
        hit.consider({{0,1}, ry - b.center.y});
        hit.consider({{0,-1}, b.center.y + ry - extent});
        for (const Building& building : city.buildings) {
            const Rect r = building.box;
            if (b.center.x + rx <= r.x || b.center.x - rx >= r.x+r.w ||
                b.center.y + ry <= r.y || b.center.y - ry >= r.y+r.h) continue;
            hit.consider(intersect(b, {r.center(), {1,0}, {r.w/2, r.h/2}}));
        }
        // No pair of vehicle envelopes can reach beyond 6 m.
        for (const auto* pool : {&cars, &life.traffic}) {
            for (const Car& other : *pool) {
                if (&other == &car || lengthSq(car.pos - other.pos) >= 36) continue;
                Contact c = intersect(b, body(other));
                c.velocity = other.vel;
                hit.consider(c);
            }
        }
        for (const Ped& person : life.people) {
            if (lengthSq(car.pos - person.pos) >= 16) continue;
            // Walkers already keep 0.52 m away. A wider contact radius here
            // could let a passer-by push a parked or stationary car.
            Contact c = intersect(person.pos, 0.50f, b);
            c.normal = -c.normal;
            c.pedestrian = true;
            hit.consider(c);
        }
        return hit;
    }

    Contact footContact(Vec pos, float radius) const {
        Contact hit;
        for (const auto* pool : {&cars, &life.traffic}) {
            for (const Car& car : *pool) {
                if (lengthSq(pos - car.pos) >= 16) continue;
                hit.consider(intersect(pos, radius, body(car)));
            }
        }
        for (const Ped& person : life.people) {
            const Vec delta = pos - person.pos;
            const float limit = radius + footRadius;
            if (lengthSq(delta) >= limit*limit) continue;
            const float d = length(delta);
            hit.consider({d > 0.0001f ? delta/d : Vec{1,0}, limit - d});
        }
        return hit;
    }
};

void walk(const Surroundings& world, Player& player, const Controls& input, float dt) {
    if (dt <= 0) return;
    const Vec wish = input.move / std::max(1.0f, length(input.move));
    const float top = input.sprint ? 6.4f : 3.4f;
    const Vec change = wish*top - player.vel;
    player.vel += unit(change)*std::min(length(change), 26*dt);
    if (lengthSq(wish) > 0.001f) {
        const float target = std::atan2(wish.y, wish.x);
        const float turn = std::remainder(target - player.yaw, 2*pi);
        player.yaw = std::remainder(player.yaw + std::clamp(turn, -13*dt, 13*dt), 2*pi);
    }
    Vec next = slide(world.city, player.pos, player.vel*dt, footRadius);
    for (int pass = 0; pass < 5; ++pass) {
        const Contact c = world.footContact(next, footRadius);
        if (c.depth <= 0) {
            const Vec moved = next - player.pos;
            player.vel = unit(moved)*std::min(length(moved)/dt, top);
            const float cycle = input.sprint ? 2.2f : 1.6f;
            player.stride = std::fmod(player.stride + length(moved)*(2*pi/cycle), 2*pi);
            player.pos = next;
            return;
        }
        next = slide(world.city, next, c.normal*(c.depth+0.001f), footRadius);
    }
    player.vel = {};
}

bool unobstructed(const City& city, Vec from, Vec to) {
    const Vec delta = to - from;
    return lengthSq(slide(city, from, delta, 0.20f) - to) < 0.0001f;
}

int nearestCar(const Surroundings& world, Vec pos) {
    int nearest = -1;
    float best = 3.8f * 3.8f;
    for (int i = 0; i < static_cast<int>(world.cars.size()); ++i) {
        const Car& car = world.cars[i];
        const Vec to = car.pos - pos;
        if (!car.parked || lengthSq(to) >= best) continue;
        // A door around a corner is out of reach even if the car is close enough.
        if (!unobstructed(world.city, pos, car.pos)) continue;
        best = lengthSq(to);
        nearest = i;
    }
    return nearest;
}

bool exitPoint(const Surroundings& world, const Car& car, Vec& destination) {
    const Box box = body(car);
    const Vec side = right(box.axis);
    auto available = [&](Vec pos) {
        constexpr float padding = footRadius + 0.15f;
        if (!clear(world.city, pos, padding) || world.footContact(pos, padding).depth > 0 ||
            !unobstructed(world.city, car.pos, pos))
            return false;
        destination = pos;
        return true;
    };
    // Prefer the sidewalk of a legally parked car, then the other door and ends.
    for (float sign : {1.0f, -1.0f}) {
        const Vec door = car.pos + side*(sign*(box.half.y + 0.85f));
        for (float offset : {0.0f, 0.6f, -0.6f})
            if (available(door + box.axis*(offset*box.half.x))) return true;
    }
    for (float sign : {-1.0f, 1.0f})
        if (available(car.pos + box.axis*(sign*(box.half.x + 0.85f)))) return true;
    // In a tight pile-up find the nearest patch of pavement outside the cars.
    for (float radius = 2; radius <= 8; radius += 0.5f)
        for (int i = 0; i < 24; ++i)
            if (available(car.pos + direction(i*pi/12)*radius)) return true;
    return false;
}

// Limit speed to the distance needed to stop before a walker crosses the bonnet.
// Leave the simulation's pedestrian positions and paths in its own control.
void yieldToPeople(Car& car, const std::vector<Ped>& people, float dt) {
    const float speed = length(car.vel);
    if (speed <= 0.001f) return;
    constexpr float emergencyBrake = 36.0f;
    const Box b = body(car);
    const Vec travel = car.vel/speed;
    const float front = b.projection(travel);
    const Vec side = right(travel);
    const float width = b.projection(side) + 0.50f;
    float cap = speed;
    for (const Ped& ped : people) {
        const Vec delta = ped.pos - car.pos;
        const float ahead = dot(delta, travel);
        if (ahead <= 0) continue;
        const float gap = std::max(0.0f, ahead - front - 0.9f);
        const float toward = std::max(0.0f, -dot(ped.vel, travel));
        // Allow for the current tick of travel before the next brake input.
        const float closing = cap + toward + emergencyBrake*dt*0.5f;
        if (2*emergencyBrake*gap >= closing*closing) continue;
        // Check the whole interval from the front reaching the walker to
        // the rear passing them. This also applies when driving in reverse.
        const float along = std::max(0.1f, speed - dot(ped.vel, travel));
        const float enter = std::min(0.75f, gap/along);
        const float leave = std::min(1.0f, (ahead + front + 0.5f)/along);
        const float first = dot(delta + ped.vel*enter, side);
        const float last = dot(delta + ped.vel*leave, side);
        if (std::min(first, last) > width || std::max(first, last) < -width) continue;
        cap = std::max(0.0f, std::sqrt(2*emergencyBrake*gap) - toward - emergencyBrake*dt*0.5f);
    }
    if (cap < speed) {
        car.vel = travel*cap;
        car.braking = true;
    }
}

void handle(Car& car, const Player& driver, const Controls& input,
            float wet, float dt, Motion& motion) {
    const CarSpec& spec = carSpec(car.model);
    const bool paved = onRoad(car.pos);
    const float grip = (1 + 0.13f*driver.grip)*(1 - 0.35f*wet)*(paved ? 1.0f : 0.8f);
    const float maxSpeed = spec.topSpeed*(1 + 0.06f*driver.engine)*(1 - 0.30f*car.damage)
                           * (paved ? 1.0f : 0.65f);
    const float pedal = std::clamp(-input.move.y, -1.0f, 1.0f);
    const float steering = std::clamp(input.move.x, -1.0f, 1.0f);
    const Vec nose = direction(car.yaw);
    float speed = dot(nose, car.vel);
    const float lateral = dot(right(nose), car.vel);
    car.steer = approach(car.steer, steering, (steering == 0 ? 7 : 5)*dt);
    // The opposing pedal is a service brake until the car stops, then reverse.
    const bool service = pedal*speed < 0;
    car.braking = input.brake || service;
    if (car.braking) {
        const float lock = input.brake ? 1 - 0.4f*std::abs(car.steer) : 1.0f;
        speed = approach(speed, 0, spec.brakes*lock*(0.45f + 0.55f*grip)*dt);
    } else if (pedal != 0) {
        const float cap = pedal > 0 ? maxSpeed : 8.0f;
        const float revs = std::min(1.0f, std::abs(speed)/cap);
        const float torque = spec.acceleration*(1 + 0.105f*driver.engine)*(1 - 0.20f*car.damage)
                             * (1 - 0.6f*revs*revs) * (pedal > 0 ? 1.0f : 0.70f);
        const float accel = std::abs(speed) > cap ? 9.0f : torque*std::abs(pedal);
        speed = approach(speed, std::copysign(cap, pedal), accel*dt);
    } else {
        speed = approach(speed, 0, (2.4f + 0.10f*std::abs(speed))*dt);
    }

    const float pace = std::min(1.0f, std::abs(speed)/spec.topSpeed);
    const float pivot = input.brake ? 1 + 0.8f*std::min(1.0f, std::abs(speed)/10) : 1.0f;
    const float turn = car.steer*spec.steering*std::clamp(speed/8, -1.0f, 1.0f)
                       * (1 - 0.45f*pace) * pivot;
    car.yaw = std::remainder(car.yaw + turn*dt, 2*pi);
    car.roll += (-0.003f*turn*speed - car.roll)*std::min(1.0f, 8*dt);

    // Rotate the chassis, then dissipate sideways slip in the new tyre frame.
    // A handbrake turn retains momentum across the car until the tyres bite again.
    const Vec velocity = nose*speed + right(nose)*lateral;
    const Vec forward = direction(car.yaw);
    const float slip = dot(velocity, right(forward));
    const float damping = spec.grip*grip*(input.brake && std::abs(speed) > 3 ? 0.14f : 1.0f);
    const float sideways = approach(slip*std::exp(-damping*dt), 0, 0.45f*dt);
    car.vel = forward*dot(velocity, forward) + right(forward)*sideways;
    const float locked = input.brake ? std::abs(speed)/17 : 0.0f;
    motion.skid = std::clamp(std::max(locked, (std::abs(slip) - 1.6f)/6), 0.0f, 1.0f);
}

// Resolve one short move against as many faces as meet at this corner.
bool resolve(const Surroundings& world, Car& car, float& hardest) {
    for (int pass = 0; pass < 6; ++pass) {
        const Contact c = world.vehicleContact(car);
        if (c.depth <= 0) return true;
        car.pos += c.normal*(c.depth + 0.001f);
        const float inward = -dot(c.normal, car.vel);
        if (inward <= 0) continue;
        if (c.pedestrian) {
            car.braking = true;
            car.vel = {};
            continue;
        }
        const float closing = std::max(0.0f, inward + dot(c.normal, c.velocity));
        hardest = std::max(hardest, std::min(2*inward, closing));
        car.vel += c.normal*(std::min(inward, closing)*(closing > 3 ? 1.08f : 1.0f));
    }
    return false;
}

void drive(const Surroundings& world, Car& car, const Player& driver,
           const Controls& input, float wet, float dt, Motion& motion) {
    if (dt <= 0) return;
    const Vec start = car.pos;
    const float yaw = car.yaw;
    handle(car, driver, input, wet, dt, motion);
    yieldToPeople(car, world.life.people, dt);

    // A fast coupe covers nearly 70 cm per tick. Limit each collision query
    // to 20 cm of travel including the arc swept by a turning bumper.
    const float turn = std::remainder(car.yaw - yaw, 2*pi);
    const float sweep = length(car.vel)*dt + 3*std::abs(turn);
    const int steps = std::max(1, static_cast<int>(std::ceil(sweep/0.20f)));
    float hardest = 0;
    car.yaw = yaw;
    for (int i = 0; i < steps; ++i) {
        const Vec before = car.pos;
        const float heading = car.yaw;
        car.yaw = std::remainder(yaw + turn*((i+1.0f)/steps), 2*pi);
        car.pos += car.vel*(dt/steps);
        if (!resolve(world, car, hardest)) {
            car.pos = before;
            car.yaw = heading;
            car.vel = {};
            break;
        }
    }
    car.wheel = std::fmod(car.wheel + dot(car.pos-start, direction(car.yaw))/0.33f, 2*pi);
    motion.impact = std::clamp((hardest - 1.4f)/18.6f, 0.0f, 1.0f);
    const float damage = std::max(0.0f, hardest - 3)*(0.010f + 0.00018f*hardest);
    car.damage = std::clamp(car.damage + damage/(1 + 0.34f*driver.armor), 0.0f, 1.0f);
}

} // namespace

Motion movePlayer(const City& city, Player& player, std::vector<Car>& cars, Life& life,
                  const Controls& input, float wet, float dt) {
    const Surroundings world{city, cars, life};
    Motion result;
    if (player.car < 0 || player.car >= static_cast<int>(cars.size())) {
        player.car = -1;
        walk(world, player, input, dt);
        const int nearby = nearestCar(world, player.pos);
        if (nearby < 0) return result;
        if (!input.enter) {
            result.hint = "[F] Drive ";
            result.hint += carSpec(cars[nearby].model).name;
            return result;
        }
        player.car = nearby;
        result.entered = true;
    }
    Car& car = cars[player.car];
    car.parked = false;
    if (input.enter && !result.entered) {
        if (lengthSq(car.vel) > exitSpeed*exitSpeed) {
            result.hint = "Slow down to exit";
        } else if (exitPoint(world, car, player.pos)) {
            car.parked = true;
            car.vel = player.vel = {};
            car.roll = car.steer = 0;
            car.braking = false;
            player.yaw = car.yaw;
            player.car = -1;
            result.exited = true;
            return result;
        } else {
            result.hint = "Move to an open area to exit";
        }
    }
    drive(world, car, player, input, std::clamp(wet, 0.0f, 1.0f), dt, result);
    player.pos = car.pos;
    player.vel = car.vel;
    player.yaw = car.yaw;
    if (result.hint.empty() && lengthSq(car.vel) <= exitSpeed*exitSpeed)
        result.hint = "[F] Exit";
    return result;
}

} // namespace safira
