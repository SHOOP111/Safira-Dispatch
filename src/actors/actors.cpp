#include "shapes.hpp"
#include "safira/drive.hpp"

namespace safira {
namespace actors {
namespace {

void softSpot(const Frame& f, V center, float rx, float rz, Color col) {
    const Ring edge = ring(f, center, rx, rz);
    const V p = f.at(center);
    for (int i = 0; i < 8; ++i) {
        color(col);
        vertex(p);
        rlColor4ub(col.r, col.g, col.b, 0);
        vertex(edge[(i + 1) % 8]);
        vertex(edge[i]);
    }
}

void carGround(const View& view, const Car& car, bool occupied) {
    const CarSpec& spec = carSpec(car.model);
    const float x = spec.length*0.50f, z = spec.width*0.50f;
    const float height = car.model == Model::Van ? 1.95f : 1.36f;
    const Frame road = pose(car.pos, car.yaw, 0.052f);
    const Frame shadow = pose(car.pos + Vec{0.25f, 0.16f}*height, car.yaw, 0.049f);
    cap(ring(shadow, {}, x + 0.22f, z + 0.20f, 0.20f),
        paint(0x2b233f, channel(72 - 42*view.night)), false);
    cap(ring(road, {}, x + 0.02f, z + 0.04f, 0.15f), paint(0x19162d, 86), false);
    if (car.parked && !occupied) return;

    const float lamps = std::clamp(view.night*1.5f + view.wet*0.5f - 0.16f, 0.0f, 1.0f);
    const float reflection = 1 + view.wet*0.44f;
    for (float side : {-1.0f, 1.0f}) {
        if (lamps > 0) {
            // Near hot spot and broad soft fan on the paving, with a small
            // lateral spread from each lens. Keep pools below the tires.
            const Frame beam = road.moved({x, 0.003f, z*side*0.64f}).turn(side*0.10f);
            softSpot(beam, {2.45f, 0, 0}, 3.04f, 1.46f, paint(0xffdf8c, channel(80*lamps*reflection)));
            softSpot(beam, {0.68f, 0.002f, 0}, 1.35f, 0.67f, paint(0xffefb8, channel(129*lamps)));
        }
        if (car.braking || lamps > 0) {
            const float strength = car.braking ? 84 : lamps*32;
            softSpot(road, {-x - 0.36f, 0.004f, z*side*0.62f}, 1.26f, 0.63f,
                     paint(0xff3621, channel(strength*reflection)));
        }
    }
}

void footShadow(Vec pos, float night) {
    const Frame ground = pose(pos, 0.588f, 0.057f);
    cap(ring(ground, {0.45f, 0, 0}, 0.78f, 0.29f), paint(0x2b233f, channel(80 - 52*night)), false);
    softSpot(ground, {0, 0.002f, 0}, 0.51f, 0.42f, paint(0x211c32, 145));
}

} // namespace
} // namespace actors

void drawActors(const View& view, const Player& player, const std::vector<Car>& cars,
                const Life& life) {
    const auto& camera = view.camera.position;
    actors::eye = {camera.x, camera.y, camera.z};
    const auto visible = [&](Vec pos, float padding) {
        const float r = view.radius + padding;
        return lengthSq(pos - view.focus) <= r*r;
    };
    const auto eachCar = [&](auto draw) {
        for (int i = 0; i < static_cast<int>(cars.size()); ++i) {
            if (visible(cars[i].pos, 8)) draw(cars[i], i == player.car);
        }
        for (const Car& car : life.traffic) {
            if (visible(car.pos, 8)) draw(car, false);
        }
    };

    rlBegin(RL_TRIANGLES);
    eachCar([&](const Car& car, bool occupied) { actors::carGround(view, car, occupied); });
    for (const Ped& ped : life.people) {
        if (visible(ped.pos, 2)) actors::footShadow(ped.pos, view.night);
    }
    if (player.car < 0) actors::footShadow(player.pos, view.night);

    eachCar([&](const Car& car, bool occupied) {
        actors::vehicle(view, car, occupied ? &player : nullptr);
    });
    for (const Ped& ped : life.people) {
        if (visible(ped.pos, 2)) {
            actors::person(view, ped.pos, ped.vel, ped.yaw, ped.stride, static_cast<unsigned>(ped.style), false);
        }
    }
    if (player.car < 0) {
        actors::person(view, player.pos, player.vel, player.yaw, player.stride, 0, true);
    }
    rlEnd();
}

} // namespace safira
