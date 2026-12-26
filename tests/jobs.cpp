#include "check.hpp"
#include "safira/jobs.hpp"
#include "safira/session.hpp"

#include <bit>
#include <limits>
#include <set>

namespace {

using namespace safira;

struct Shift {
    const City& city;
    Jobs jobs{};
    Player driver{};
    std::vector<Car> cars = std::vector<Car>(2);

    explicit Shift(const City& world) : city(world) {
        driver.pos = city.at(Site::Depot).pos;
        driver.car = 0;
    }

    std::vector<JobRow> menu() const { return jobMenu(jobs, city, driver, cars); }
    Target target() const { return jobTarget(jobs, city); }

    void choose(int row) {
        selectJob(jobs, city, driver, cars, row);
        CHECK(validJobs(jobs, cars));
    }

    std::string tick(float dt, bool press) {
        const auto message = updateJobs(jobs, city, driver, cars, dt, press);
        CHECK(message.size() <= 72);
        CHECK(validJobs(jobs, cars));
        return message;
    }

    void arrive(float dt = 1, bool press = true) {
        const auto t = target();
        CHECK(t.active);
        CHECK(t.title.size() <= 28 && t.detail.size() <= 48);
        driver.pos = t.pos;
        if (driver.car >= 0) cars[driver.car].pos = driver.pos;
        tick(dt, press);
    }
};

void passenger(const City& city) {
    Shift s(city);
    CHECK(validJobs(s.jobs, s.cars));
    CHECK(!s.target().active);
    s.choose(-1);
    s.choose(9);
    CHECK(!s.jobs.active());
    s.choose(0);
    CHECK(s.jobs.slot == 0 && s.jobs.step == 0);
    CHECK(s.target().title == city.at(Site::Depot).name);
    s.driver.car = -1;
    s.arrive();
    CHECK(s.jobs.step == 0);
    s.driver.car = 0;
    s.cars[0].vel.x = 5;
    s.arrive();
    CHECK(s.jobs.step == 0);
    s.cars[0].vel.x = 0;
    s.arrive();
    CHECK(s.jobs.step == 1 && s.jobs.car == 0);
    s.tick(1, true); // the last stop is still far away
    CHECK(s.jobs.step == 1 && s.jobs.remaining == 0);
    s.driver.car = 1;
    s.arrive();
    CHECK(s.jobs.active());
    s.driver.car = 0;
    s.arrive();
    const int perfectPay = s.driver.money;
    CHECK(s.jobs.completed == 1 && s.jobs.perfect == 1 && s.jobs.board == 1);
    CHECK(!s.target().active && s.driver.reputation == 1);

    Shift rough(city);
    rough.choose(0);
    rough.arrive();
    rough.cars[0].damage = 0.08f;
    rough.arrive();
    CHECK(rough.jobs.completed == 1 && rough.jobs.perfect == 0);
    CHECK(rough.driver.money == perfectPay - 50);
    s.choose(0);
    s.arrive();
    s.choose(1); // active info rows cannot accept a second job
    s.choose(8);
    CHECK(s.jobs.slot == 0 && s.jobs.step == 1 && s.jobs.guide == -1);
    s.choose(2);
    CHECK(!s.jobs.active() && s.jobs.board == 2 && s.driver.money == perfectPay);
}

void fragile(const City& city) {
    Shift s(city);
    s.cars[0].damage = 0.9f;
    s.choose(1);
    s.arrive();
    CHECK(s.jobs.step == 0);
    s.cars[0].damage = 0.3f;
    s.arrive();
    CHECK(s.jobs.step == 1 && s.jobs.startDamage == 0.3f);
    s.cars[0].damage = 0.47f;
    s.choose(6);
    CHECK(s.cars[0].damage == 0.47f && !s.menu()[6].enabled);
    s.arrive();
    CHECK(s.jobs.completed == 1 && !s.jobs.active() && s.jobs.perfect == 0);

    Shift broken(city);
    broken.choose(1);
    broken.arrive();
    broken.cars[0].damage = 0.18f;
    broken.driver.car = -1;
    broken.tick(1, false);
    CHECK(!broken.jobs.active() && broken.jobs.completed == 0);
    CHECK(broken.driver.money == 120 && broken.jobs.board == 1);

    broken.choose(1); // next offer is a timed shipment
    broken.driver.car = 0;
    broken.tick(500, false);
    CHECK(broken.jobs.step == 0 && broken.jobs.remaining == 0);
    broken.arrive();
    CHECK(broken.jobs.remaining > 0);
    broken.driver.car = -1;
    broken.tick(broken.jobs.remaining, false);
    CHECK(!broken.jobs.active() && broken.jobs.board == 2);
    CHECK(broken.jobs.completed == 0);
}

void rally(const City& city) {
    Shift s(city);
    s.choose(2);
    s.arrive();
    const float budget = s.jobs.remaining;
    CHECK(budget > 0 && s.jobs.step == 1);
    s.driver.car = 1;
    s.arrive(1, false); // changing cars never advances a gate
    CHECK(s.jobs.step == 1 && s.jobs.remaining == budget - 1);
    s.driver.car = 0;
    s.cars[0].vel.y = 22;
    for (int i = 1; i <= 8; ++i) {
        CHECK(s.jobs.step == i && onRoad(s.target().pos));
        s.arrive(8, false);
    }
    CHECK(!s.jobs.active() && s.jobs.completed == 1 && s.jobs.perfect == 1);
    CHECK(s.jobs.records[0] == 65);
    s.cars[0].vel = {};
    s.jobs.board = 0;
    s.choose(2);
    s.arrive();
    for (int i = 1; i <= 8; ++i) s.arrive(12, false);
    CHECK(s.jobs.records[0] == 65 && s.jobs.perfect == 1 && s.jobs.completed == 2);
    s.choose(2);
    s.arrive();
    s.arrive(s.jobs.remaining, false);
    CHECK(!s.jobs.active() && s.jobs.completed == 2 && s.jobs.records[1] == 0);
}

void purchases(const City& city) {
    Shift s(city);
    s.choose(7);
    s.choose(3);
    CHECK(s.jobs.library == 0 && s.driver.engine == 0 && s.driver.money == 120);
    s.cars[0].damage = 0.5f;
    s.cars[0].vel.x = 8;
    s.choose(6);
    CHECK(s.cars[0].damage == 0.5f);
    s.cars[0].vel = {};
    s.choose(6);
    CHECK(s.cars[0].damage == 0 && s.driver.money == 55);
    s.choose(6);
    CHECK(s.driver.money == 55);
    s.driver.money = 10000;
    for (int row = 3; row <= 5; ++row) {
        for (int i = 0; i < 3; ++i) {
            const int funds = s.driver.money;
            CHECK(s.menu()[row].enabled);
            s.choose(row);
            CHECK(s.driver.money >= 0 && s.driver.money < funds);
        }
        const int funds = s.driver.money;
        CHECK(!s.menu()[row].enabled);
        s.choose(row);
        CHECK(s.driver.money == funds);
    }
    CHECK(s.driver.grip == 3 && s.driver.engine == 3 && s.driver.armor == 3);
    s.driver.money = 960;
    for (int stage = 1; stage <= 3; ++stage) {
        s.choose(7);
        CHECK(s.jobs.library == stage);
    }
    CHECK(s.driver.money == 0 && s.driver.reputation == 6);
    s.choose(7);
    CHECK(s.jobs.slot == 3 && s.target().title == city.at(Site::Library).name);
    std::set<std::string> stops;
    for (int i = 0; i < 4; ++i) {
        CHECK(stops.insert(s.target().title).second);
        s.arrive();
    }
    CHECK(s.driver.money > 0 && s.driver.reputation == 10);
    CHECK(!s.jobs.active() && s.jobs.completed == 1 && s.jobs.library == 3);
    CHECK(s.menu()[7].enabled);
}

void brokeDriver(const City& city) {
    Shift s(city);
    s.driver.money = 0;
    for (auto& car : s.cars) car.damage = 1;
    s.choose(1);
    s.arrive();
    CHECK(s.jobs.step == 0 && !s.menu()[6].enabled);
    s.choose(2);
    // A failed pickup with no repair budget must have a way out. Passenger
    // work requires neither a deposit nor a minimum vehicle condition.
    s.choose(0);
    s.arrive();
    s.arrive();
    CHECK(s.jobs.completed == 1 && s.jobs.perfect == 0);
    CHECK(s.menu()[6].enabled);
    s.choose(6);
    CHECK(s.cars[0].damage == 0 && s.driver.money >= 0);
}

void cityTrail(const City& city) {
    Shift s(city);
    s.driver.car = -1;
    s.choose(8);
    CHECK(s.target().active && !s.jobs.active());
    s.choose(8);
    CHECK(!s.target().active);
    s.choose(8);
    const int total = static_cast<int>(Site::Count) - 1;
    for (int visited = 1; visited <= total; ++visited) {
        CHECK(s.jobs.guide > 0);
        s.arrive(1, false);
        CHECK(std::popcount(s.jobs.discoveries) == visited);
        const int funds = s.driver.money;
        s.tick(1, false);
        CHECK(s.driver.money == funds);
    }
    CHECK(s.driver.money == 120 + 10 * (total - 1) + 250 && s.driver.reputation == 5);
    CHECK(!s.menu()[8].enabled && !s.target().active && s.jobs.guide == -1);
}

void generatedOffers(const City& city) {
    std::set<std::string> pairs;
    for (int board = 0; board < 90; ++board) {
        Shift s(city);
        s.jobs.board = static_cast<std::uint32_t>(board);
        s.jobs.library = 3;
        const auto menu = s.menu();
        CHECK(menu.size() == 9);
        for (const auto& row : menu) {
            CHECK(!row.title.empty() && !row.detail.empty());
            CHECK(row.title.size() <= 39 && row.detail.size() <= 75);
        }
        pairs.insert(menu[0].detail);
        s.choose(1);
        const int drops = board % 3 == 2 ? 3 : 1;
        std::set<std::string> stops;
        for (int i = 0; i <= drops; ++i) {
            const Shift resumed = s;
            CHECK(resumed.target().title == s.target().title);
            CHECK(distance(resumed.target().pos, s.target().pos) == 0);
            CHECK(stops.insert(s.target().title).second);
            s.arrive();
        }
        CHECK(!s.jobs.active() && s.jobs.completed == 1);
    }
    CHECK(pairs.size() == 90);
}

void saveValidation(const City& city) {
    Shift s(city);
    auto invalid = [&](Jobs job) { CHECK(!validJobs(job, s.cars)); };
    Jobs j{};
    j.slot = -2;
    invalid(j);
    j.slot = 4;
    invalid(j);
    j.slot = std::numeric_limits<int>::max();
    invalid(j);
    j = Jobs{};
    j.guide = static_cast<int>(Site::Count);
    invalid(j);
    j.guide = 1;
    j.discoveries = 2;
    invalid(j);
    j = Jobs{};
    j.slot = 3;
    invalid(j);
    s.choose(2);
    s.arrive();
    j = s.jobs;
    j.remaining = std::numeric_limits<float>::quiet_NaN();
    invalid(j);
    j = s.jobs;
    j.records[1] = std::numeric_limits<float>::infinity();
    invalid(j);
    j = s.jobs;
    j.car = 2;
    invalid(j);
    j = s.jobs;
    j.step = 9;
    invalid(j);
    j = s.jobs;
    j.guide = 2;
    invalid(j);
    s.cars.clear();
    s.tick(1, false);
    CHECK(!s.jobs.active());
}

void handoff() {
    Session game;
    Run& run = game.run;
    // The depot hosts both the first pickup and the first conversation.
    // On foot, an unsuccessful pickup must not also enter dialogue.
    const auto opening = storyTarget(run.story, game.city);
    CHECK(opening.active && distance(opening.pos, run.player.pos) == 0);
    selectJob(run.jobs, game.city, run.player, run.cars, 0);
    game.step({}, true);
    CHECK(!run.story.talking && run.jobs.active() && run.jobs.step == 0);
    selectJob(run.jobs, game.city, run.player, run.cars, 2);
    CHECK(!run.jobs.active() && game.destination().title == opening.title);
    game.step({}, true);
    CHECK(run.story.talking && validStory(run.story));
    const auto ticks = run.ticks;
    game.step({}, true);
    CHECK(run.ticks == ticks && run.story.page == 0);
    for (int pages = 0; run.story.talking; ++pages) {
        CHECK(pages < 15);
        advanceStory(run.story, run.player);
    }
    const auto next = storyTarget(run.story, game.city);
    CHECK(next.active && next.title != opening.title);
    const int stage = run.story.stage;
    const int funds = run.player.money;

    // Neither a pinned trail nor an abandoned delivery should hide the story
    // after a depot recovery. Fleet wear and paid project progress survive.
    selectJob(run.jobs, game.city, run.player, run.cars, 8);
    CHECK(run.jobs.guide > 0);
    selectJob(run.jobs, game.city, run.player, run.cars, 1);
    CHECK(run.jobs.guide == -1 && run.jobs.active());
    CHECK(!run.cars.empty());
    run.cars[0].damage = 0.25f;
    run.jobs.library = 2;
    game.setPin(game.city.at(Site::Souk).pos);
    game.returnToDepot();
    CHECK(!run.jobs.active() && !run.pin && run.player.car == -1);
    CHECK(run.jobs.library == 2 && run.cars[0].damage == 0.25f);
    CHECK(run.story.stage == stage && run.player.money == funds);
    CHECK(game.destination().title == next.title);
    CHECK(validJobs(run.jobs, run.cars) && validStory(run.story));
}

void timedResume() {
    Session before;
    Run& run = before.run;
    CHECK(!run.cars.empty());
    run.jobs.board = 1; // express service
    selectJob(run.jobs, before.city, run.player, run.cars, 1);
    run.player.car = 0;
    run.cars[0].pos = run.player.pos = before.destination().pos;
    run.cars[0].damage = 0.125f;
    updateJobs(run.jobs, before.city, run.player, run.cars, tick, true);
    CHECK(run.jobs.car == 0 && run.jobs.remaining > 10);
    updateJobs(run.jobs, before.city, run.player, run.cars, 7.5f, false);
    CHECK(validJobs(run.jobs, run.cars));
    const Run snapshot = run;
    const auto marker = before.destination();
    Session restored;
    restored.resume(snapshot);
    Run& resumed = restored.run;
    CHECK(restored.destination().title == marker.title);
    CHECK(distance(restored.destination().pos, marker.pos) == 0);
    CHECK(resumed.jobs.slot == 1 && resumed.jobs.step == 1 && resumed.jobs.car == 0);
    CHECK(resumed.jobs.remaining == snapshot.jobs.remaining);
    CHECK(resumed.jobs.startDamage == snapshot.jobs.startDamage);
    // Finishing on a resumed shift pays exactly once.
    resumed.cars[0].pos = resumed.player.pos = marker.pos;
    updateJobs(resumed.jobs, restored.city, resumed.player, resumed.cars, tick, true);
    CHECK(!resumed.jobs.active() && resumed.jobs.completed == 1);
    CHECK(resumed.player.money > snapshot.player.money);
    CHECK(restored.destination().title == storyTarget(resumed.story, restored.city).title);

    // An expired job and a story marker may coincide. Consuming the final
    // job input must leave the first line of the story for the next press.
    restored.resume(snapshot);
    resumed.player.car = -1;
    resumed.player.pos = restored.city.at(Site::Depot).pos;
    resumed.jobs.remaining = tick;
    restored.step({}, true);
    CHECK(!resumed.jobs.active() && !resumed.story.talking);
    CHECK(resumed.jobs.completed == 0 && resumed.player.money == snapshot.player.money);
    restored.step({}, true);
    CHECK(resumed.story.talking);
}

} // namespace

void testJobs() {
    const auto city = safira::makeCity();
    passenger(city);
    fragile(city);
    rally(city);
    purchases(city);
    brokeDriver(city);
    cityTrail(city);
    generatedOffers(city);
    saveValidation(city);
    handoff();
    timedResume();
}
