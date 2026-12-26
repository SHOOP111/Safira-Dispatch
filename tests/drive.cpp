#include "check.hpp"
#include "safira/drive.hpp"

namespace {

using namespace safira;

constexpr float tick = 1.0f/60;
constexpr Vec start{80,grid(4)};

struct Road {
    City city;
    Life life;
    std::vector<Car> cars{Car{}};
    Player player;
    Controls input;

    explicit Road(float speed = 0) {
        player.car = 0;
        cars[0].parked = false;
        cars[0].pos = player.pos = start;
        cars[0].vel = player.vel = {speed,0};
    }

    Motion run(int count = 1, float wet = 0) {
        Motion m;
        while (count-- > 0) {
            m = movePlayer(city, player, cars, life, input, wet, tick);
            CHECK(m.impact >= 0 && m.impact <= 1);
            CHECK(m.skid >= 0 && m.skid <= 1);
            if (player.car >= 0) {
                const auto& car = cars.at(player.car);
                CHECK(!car.parked);
                CHECK(car.damage >= 0 && car.damage <= 1);
                CHECK(distance(car.pos, player.pos) == 0);
                CHECK(distance(car.vel, player.vel) == 0);
                CHECK(car.yaw == player.yaw);
            }
        }
        return m;
    }
};

void fleetAndDepot() {
    Road r;
    r.city = makeCity();
    r.cars = parkCars(r.city);
    populate(r.city, r.life);
    CHECK(r.cars.size() >= 100);
    std::array<int, static_cast<int>(Model::Count)> models{};
    for (std::size_t i = 0; i < r.cars.size(); ++i) {
        const Car& car = r.cars[i];
        ++models.at(static_cast<int>(car.model));
        CHECK(car.parked && car.damage == 0 && lengthSq(car.vel) == 0);
        CHECK(onRoad(car.pos) && clear(r.city, car.pos, 3));
        const Vec lane = car.pos - right(direction(car.yaw))*5.1f;
        const float offset = std::abs(direction(car.yaw).x) > 0.5f ? lane.y : lane.x;
        CHECK(std::abs(std::remainder(offset-margin, pitch)) < 0.001f);
        for (std::size_t j = i+1; j < r.cars.size(); ++j)
            CHECK(distance(car.pos, r.cars[j].pos) > 6);
    }
    for (int count : models) CHECK(count >= 10);
    for (const auto& place : r.city.places)
        CHECK(std::any_of(r.cars.begin(), r.cars.end(), [&](const Car& car) {
            return distance(car.pos, place.pos) < 3.8f;
        }));

    r.player.car = -1;
    r.player.pos = r.city.at(Site::Depot).pos;
    const Vec parked = r.cars.front().pos;
    CHECK(r.cars.front().model == Model::Compact && r.cars.front().paint == 0);
    CHECK(r.run().hint.find("[F]") != std::string::npos);
    r.input.enter = true;
    CHECK(r.run().entered && r.player.car == 0);
    CHECK(distance(r.player.pos, parked) < 0.001f);
    r.input.enter = false;
    for (int i = 0; i < 90; ++i) {
        live(r.city, r.life, r.player, r.cars, i*tick, tick, false);
        CHECK(r.run().impact == 0);
    }
    CHECK(distance(r.player.pos, parked) < 0.01f);
    r.input.enter = true;
    CHECK(r.run().exited && r.player.car == -1 && r.cars[0].parked);
    CHECK(clear(r.city, r.player.pos, 0.35f) && distance(r.player.pos, parked) > 1.3f);
}

void accelerationAndBraking() {
    for (int i = 0; i < static_cast<int>(Model::Count); ++i) {
        Road r;
        const Model model = static_cast<Model>(i);
        r.cars[0].model = model;
        r.input.move.y = -1;
        r.run(420);
        CHECK(std::abs(r.player.vel.x - carSpec(model).topSpeed) < 0.01f);
        r.input.enter = true;
        CHECK(!r.run().exited && r.player.car == 0);
        r.input.enter = false;
        r.input.brake = true;
        CHECK(r.run().skid > 0.4f && r.cars[0].braking);
        r.run(180);
        CHECK(length(r.player.vel) < 0.01f);
    }

    Road tuned, stock, damaged;
    tuned.player.engine = 3;
    damaged.cars[0].damage = 1;
    for (auto* r : {&tuned, &stock, &damaged}) {
        r->input.move.y = -1;
        r->run(360);
    }
    CHECK(tuned.player.vel.x > stock.player.vel.x + 4);
    CHECK(stock.player.vel.x > damaged.player.vel.x && damaged.player.vel.x > 10);
    stock.input.move.y = 1;
    stock.run(30);
    CHECK(stock.cars[0].braking && stock.player.vel.x > 0 && stock.player.vel.x < 20);
    stock.run(210);
    CHECK(stock.player.vel.x < -7.9f && stock.player.vel.x >= -8.01f);
    stock.input.move.x = 1;
    stock.run(12);
    CHECK(stock.player.yaw < 0);
}

void steeringAndGrip() {
    Road drift(20), turn(20), rain(20), tyres(20);
    drift.input.brake = true;
    tyres.player.grip = 3;
    for (Road* r : {&drift, &turn, &rain, &tyres}) {
        r->input.move.x = 1;
        r->run(15, r == &rain || r == &tyres ? 1.0f : 0.0f);
        CHECK(r->player.yaw > 0 && r->player.pos.y > start.y);
    }
    auto slip = [](const Road& r) {
        return std::abs(dot(r.player.vel, right(direction(r.player.yaw))));
    };
    CHECK(drift.player.yaw > turn.player.yaw && slip(drift) > slip(turn));
    CHECK(slip(rain) > slip(turn) && slip(rain) > slip(tyres));
}

void impacts() {
    Road plain(25), protectedCar(25);
    protectedCar.player.armor = 3;
    for (Road* r : {&plain, &protectedCar}) {
        r->city.buildings.push_back({{start.x+2.2f,start.y-4,10,8}});
        CHECK(r->run().impact > 0.8f);
        CHECK(r->player.pos.x + 2.025f <= start.x+2.2f);
        CHECK(r->player.vel.x <= 0 && r->cars[0].damage > 0);
    }
    CHECK(plain.cars[0].damage > protectedCar.cars[0].damage);
    plain.input.move.y = 1;
    plain.run(60);
    CHECK(plain.player.pos.x < start.x);

    for (bool traffic : {false,true}) {
        Road r(18);
        Car obstacle;
        obstacle.pos = start + Vec{3.25f,0};
        obstacle.model = Model::Van;
        obstacle.yaw = pi/2;
        obstacle.parked = !traffic;
        (traffic ? r.life.traffic : r.cars).push_back(obstacle);
        CHECK(r.run().impact > 0.5f && r.cars[0].damage > 0);
        CHECK(r.player.pos.x + 2.025f <= obstacle.pos.x - 1.05f);
        CHECK(distance((traffic ? r.life.traffic : r.cars).back().pos, obstacle.pos) == 0);
    }

    Road edge(35);
    edge.cars[0].model = Model::Coupe;
    edge.cars[0].pos.x = extent - 2.4f;
    CHECK(edge.run().impact > 0 && edge.player.pos.x <= extent - 2.25f);
}

void walkingAndSafety() {
    Road walk;
    walk.player.car = -1;
    walk.cars.clear();
    walk.input.move = {1,1};
    walk.run(60);
    CHECK(length(walk.player.vel) > 3.3f && length(walk.player.vel) < 3.5f);
    CHECK(walk.player.stride > 0 && walk.player.yaw > 0);
    walk.input.sprint = true;
    walk.run(60);
    CHECK(length(walk.player.vel) > 6.3f && length(walk.player.vel) < 6.5f);
    walk.input = {};
    walk.run(30);
    CHECK(length(walk.player.vel) < 0.01f);

    Road door;
    door.city.buildings.push_back({{start.x-5,start.y+1.2f,10,5}});
    door.input.enter = true;
    CHECK(door.run().exited && door.player.pos.y < start.y);
    door.input.enter = false;
    door.input.move.y = 1;
    door.run(60);
    CHECK(door.player.pos.y <= start.y - 1.24f);

    Road crossing(26);
    const Vec person = start + Vec{15,0};
    crossing.life.people.push_back({person});
    crossing.input.move.y = -1;
    crossing.run(120);
    CHECK(length(crossing.player.vel) < 0.1f && crossing.cars[0].braking);
    CHECK(crossing.player.pos.x + 2.7f <= person.x && crossing.cars[0].damage == 0);
    CHECK(distance(crossing.life.people.front().pos, person) == 0);
    crossing.life.people.clear();
    crossing.run(60);
    CHECK(crossing.player.pos.x > person.x);
}

} // namespace

void testDrive() {
    fleetAndDepot();
    accelerationAndBraking();
    steeringAndGrip();
    impacts();
    walkingAndSafety();
}
