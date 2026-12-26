#include "check.hpp"
#include "safira/life.hpp"

namespace {
using namespace safira;

constexpr float dt = 1.0f / 60;
constexpr Vec center{grid(4), grid(4)};
constexpr float eastGreen = 44.0f;

void eastbound(Life& life, float x, int turn, float speed) {
    Car car;
    car.pos = center + Vec{x, 2.05f};
    car.vel = {speed, 0};
    car.parked = false;
    life.traffic.push_back(car);
    life.drivers.push_back({4, 4, 0, turn, x, 8.5f});
}

void signals() {
    CHECK(greenLight(4, 4, true, eastGreen));
    CHECK(amberLight(4, 4, true, eastGreen + 16));
    CHECK(!greenLight(4, 4, true, eastGreen + 18));
    CHECK(!greenLight(4, 4, false, eastGreen + 18));
    CHECK(greenLight(4, 4, false, eastGreen + 20));
    for (int i = 0; i < 800; ++i) {
        const float t = i * 0.125f;
        for (bool ew : {true, false}) {
            const bool go = greenLight(7, 9, ew, t);
            const bool amber = amberLight(7, 9, ew, t);
            CHECK(!(go && amber));
            if (go || amber) CHECK(!greenLight(7, 9, !ew, t) && !amberLight(7, 9, !ew, t));
            CHECK(go == greenLight(7, 9, ew, t + 39));
        }
    }
}

void queues(const City& city) {
    Life life;
    // Put the follower first to exercise queue ordering independent of spawn order.
    eastbound(life, -37, 0, 8);
    eastbound(life, -23, 0, 6);
    for (int i = 0; i < 480; ++i) {
        live(city, life, {}, {}, eastGreen + 20 + i * dt, dt, false);
        CHECK(life.traffic[1].pos.x - life.traffic[0].pos.x > 5);
    }
    const Car& front = life.traffic[1];
    CHECK(front.braking && length(front.vel) < 0.05f);
    CHECK(front.pos.x > center.x - 12.1f && front.pos.x < center.x - 11.9f);
    for (int i = 0; i < 420; ++i)
        live(city, life, {}, {}, eastGreen + 39 + i * dt, dt, false);
    CHECK(front.pos.x > center.x + 13);
    CHECK(life.traffic[0].pos.x > center.x - 10);
}

void turns(const City& city) {
    for (int turn : {-1, 1}) {
        Life life;
        eastbound(life, -20, turn, 5);
        const Car& car = life.traffic.front();
        const Driver& driver = life.drivers.front();
        bool steered = false;
        for (int i = 0; i < 600 && driver.trip == 0; ++i) {
            const Vec previous = car.pos;
            live(city, life, {}, {}, eastGreen + i * dt, dt, false);
            CHECK(distance(previous, car.pos) < 0.15f);
            CHECK(onRoad(car.pos));
            if (turn * car.steer > 0.25f) steered = true;
        }
        CHECK(steered && driver.trip == 1 && !driver.committed);
        CHECK(driver.column == 4 && driver.row == 4 + turn);
        CHECK(std::abs(car.pos.x - (center.x - turn * 2.05f)) < 0.01f);
        CHECK(car.vel.y * turn > 0 && std::abs(car.vel.x) < 0.01f);
    }
}

void yielding(const City& city) {
    Life life;
    eastbound(life, -13, 1, 0);
    // The driver's exit is occupied by an eastbound pedestrian on the south zebra.
    Ped person;
    person.pos = center + Vec{-8.2f, 8.58f};
    life.people.push_back(person);
    Walker walker;
    walker.target = center + Vec{8.2f, 8.58f};
    walker.pace = 1.35f;
    walker.crossing = true;
    life.walkers.push_back(walker);
    for (int i = 0; i < 180; ++i) {
        live(city, life, {}, {}, eastGreen + i * dt, dt, false);
        CHECK(!life.drivers.front().committed);
        CHECK(life.traffic.front().pos.x < center.x - 11.9f);
    }
    CHECK(life.people.front().pos.x > person.pos.x + 5);
    Player player;
    player.pos = center;
    live(city, life, player, {}, eastGreen + 3, dt, true);
    CHECK(life.walkers.front().attention > 0);
    CHECK(life.people.front().vel.x > 2);
    CHECK(life.drivers.front().wait > 0);

    Life blocked;
    eastbound(blocked, -34, 0, 6);
    Car parked;
    parked.pos = center + Vec{-18, 2.05f};
    const std::vector<Car> cars{parked};
    for (int i = 0; i < 240; ++i)
        live(city, blocked, {}, cars, eastGreen + i * dt, dt, false);
    CHECK(blocked.traffic.front().braking);
    CHECK(parked.pos.x - blocked.traffic.front().pos.x >= 5);
}

void population(const City& city) {
    Life a, b;
    populate(city, a);
    populate(city, b);
    populate(city, b);
    CHECK(a.traffic.size() > 180 && a.people.size() > 400);
    CHECK(a.traffic.size() == a.drivers.size() && a.traffic.size() == b.traffic.size());
    CHECK(a.people.size() == a.walkers.size() && a.people.size() == b.people.size());
    const auto cars = parkCars(city);
    Player player;
    player.pos = city.at(Site::Depot).pos;
    for (const auto& p : a.people) CHECK(distance(p.pos, player.pos) > 1.5f);
    for (int i = 0; i < 180; ++i) {
        live(city, a, player, cars, i * dt, dt, i == 60);
        live(city, b, player, cars, i * dt, dt, i == 60);
    }
    for (std::size_t i = 0; i < a.traffic.size(); ++i) {
        const Car& car = a.traffic[i];
        CHECK(!car.parked && onRoad(car.pos) && clear(city, car.pos, 1.25f));
        CHECK(lengthSq(car.pos - b.traffic[i].pos) == 0);
        CHECK(std::isfinite(car.yaw) && length(car.vel) < 12);
    }
    for (std::size_t i = 0; i < a.people.size(); ++i) {
        const Ped& p = a.people[i];
        CHECK(clear(city, p.pos, 0.35f));
        CHECK(lengthSq(p.pos - b.people[i].pos) == 0);
        CHECK(p.style == b.people[i].style && std::isfinite(p.yaw));
    }
}
} // namespace

void testLife() {
    const auto city = safira::makeCity();
    signals();
    queues(city);
    turns(city);
    yielding(city);
    population(city);
}
