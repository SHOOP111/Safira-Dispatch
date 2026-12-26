#include "check.hpp"
#include "safira/session.hpp"

#include <utility>

namespace {
using namespace safira;

constexpr Controls toggleCar{.enter = true};
constexpr Controls accelerate{.move = {0, -1}};
constexpr Controls brake{.brake = true};

void expectTarget(const Session& s, Guidance guidance, Vec pos) {
    const auto target = s.destination();
    CHECK(target.active && !target.title.empty());
    CHECK(target.guidance == guidance);
    CHECK(distance(target.pos, pos) < 0.01f);
}

void atDepot(const Session& s) {
    CHECK(s.run.player.car == -1 && lengthSq(s.run.player.vel) == 0);
    CHECK(distance(s.run.player.pos, s.city.at(Site::Depot).pos) < 0.01f);
    CHECK(!s.life.people.empty() && !s.life.traffic.empty());
    CHECK(!s.run.cars.empty());
    for (const auto& car : s.run.cars) CHECK(car.parked && lengthSq(car.vel) == 0);
    CHECK(!s.run.jobs.active() && s.run.jobs.guide == -1 && !s.run.pin);
    CHECK(validStory(s.run.story) && validJobs(s.run.jobs, s.run.cars));
}

void driveAndRestart() {
    Session s;
    atDepot(s);
    CHECK(s.run.ticks == 0);
    expectTarget(s, Guidance::Story, s.run.player.pos);
    CHECK(!s.step({}, false).motion.hint.empty());
    CHECK(s.step(toggleCar, false).motion.entered);
    CHECK(s.run.player.car == 0 && !s.run.cars.front().parked);
    const Vec start = s.run.player.pos;
    for (int i = 0; i < 38; ++i) s.step(accelerate, false);
    CHECK(distance(s.run.player.pos, start) > 1);
    CHECK(distance(s.run.player.pos, s.run.cars.front().pos) < 0.01f);
    CHECK(distance(s.run.player.pos, s.city.at(Site::Depot).pos) < storyRadius);
    CHECK(length(s.run.player.vel) > 4);
    s.step(accelerate, true);
    CHECK(!s.run.story.talking);
    CHECK(!s.step(toggleCar, false).motion.exited);
    for (int i = 0; i < 24; ++i) s.step(brake, false);
    CHECK(length(s.run.player.vel) < 0.1f);
    CHECK(s.step(toggleCar, false).motion.exited);
    CHECK(s.run.player.car == -1 && s.run.cars.front().parked);
    CHECK(clear(s.city, s.run.player.pos, 0.35f));
    CHECK(s.run.ticks == 67 && std::abs(s.run.seconds() - 67 * tick) < 0.0001f);

    s.run.cars.front().damage = 0.35f;
    s.setPin(s.city.at(Site::Station).pos);
    s.start();
    atDepot(s);
    CHECK(s.run.ticks == 0 && s.run.cars.front().damage == 0);
    CHECK(distance(s.run.cars.front().pos, start) < 0.01f);
}

void pinsAndTrail() {
    Session s;
    const Vec depot = s.run.player.pos;
    s.setPin({-200, extent + 700});
    CHECK(s.run.pin && clear(s.city, *s.run.pin, 0.55f));
    CHECK(s.run.pin->x >= 1 && s.run.pin->y <= extent - 1);
    const Rect building = s.city.buildings.front().box;
    s.setPin(building.center());
    CHECK(s.run.pin && !building.contains(*s.run.pin));
    CHECK(distance(*s.run.pin, building.center()) < 49);
    CHECK(clear(s.city, *s.run.pin, 0.55f));
    expectTarget(s, Guidance::Pin, *s.run.pin);

    auto& r = s.run;
    selectJob(r.jobs, s.city, r.player, r.cars, 8);
    CHECK(r.jobs.guide > 0);
    const int landmark = r.jobs.guide;
    const Vec first = s.city.places.at(landmark).pos;
    s.setPin(depot);
    expectTarget(s, Guidance::Pin, depot);
    const auto reached = s.step({}, false);
    CHECK(!reached.message.empty() && !reached.earned && !r.pin);
    expectTarget(s, Guidance::Job, first);

    Run saved = r;
    saved.player.pos = first;
    s.resume(std::move(saved));
    const int before = r.player.money;
    const auto found = s.step({}, false);
    CHECK(found.checkpoint && found.earned && !found.message.empty());
    CHECK((r.jobs.discoveries & (1u << landmark)) != 0);
    CHECK(r.player.money > before && r.jobs.guide > 0 && r.jobs.guide != landmark);
    expectTarget(s, Guidance::Job, s.city.places.at(r.jobs.guide).pos);
    CHECK(!s.step({}, false).earned);
    selectJob(r.jobs, s.city, r.player, r.cars, 8);
    expectTarget(s, Guidance::Story, depot);
    s.step({}, true);
    CHECK(!r.story.talking);
}

// Restore a stopped vehicle in the existing curbside bay for a remote marker.
// Exchange parking spaces so the passenger stays in the original pickup car.
void arriveByCar(Session& s, Vec marker) {
    Run saved = s.run;
    CHECK(saved.player.car >= 0);
    Car& pickup = saved.cars.at(saved.player.car);
    auto other = std::find_if(saved.cars.begin(), saved.cars.end(), [&](const Car& c) {
        return c.parked && distance(c.pos, marker) < 3.8f;
    });
    CHECK(other != saved.cars.end());
    std::swap(other->pos, pickup.pos);
    std::swap(other->yaw, pickup.yaw);
    saved.player.pos = pickup.pos;
    saved.player.yaw = pickup.yaw;
    saved.player.vel = pickup.vel = {};
    s.resume(std::move(saved));
}

void contractsAndRecovery() {
    Session s;
    auto& r = s.run;
    const Vec depot = r.player.pos;
    const Vec bay = r.cars.front().pos;
    const int initialMoney = r.player.money;
    const int stage = r.story.stage;
    selectJob(r.jobs, s.city, r.player, r.cars, 0);
    expectTarget(s, Guidance::Job, depot);
    // E at the depot belongs to the booked ride, including before entering a car.
    CHECK(!s.step({}, true).message.empty());
    CHECK(!r.story.talking && r.jobs.step == 0);
    CHECK(s.step(toggleCar, false).motion.entered);
    const auto pickup = s.step({}, true);
    CHECK(pickup.checkpoint && !pickup.earned && !r.story.talking);
    CHECK(r.jobs.step == 1 && r.jobs.car == r.player.car);
    const Vec station = s.city.at(Site::Station).pos;
    expectTarget(s, Guidance::Job, station);
    CHECK(s.step(toggleCar, false).motion.exited);
    expectTarget(s, Guidance::Job, bay);
    s.setPin(s.city.at(Site::Garden).pos);
    expectTarget(s, Guidance::Pin, s.city.at(Site::Garden).pos);
    r.pin.reset();
    expectTarget(s, Guidance::Job, bay);
    CHECK(s.step(toggleCar, false).motion.entered);
    expectTarget(s, Guidance::Job, station);

    arriveByCar(s, station);
    CHECK(validJobs(r.jobs, r.cars));
    const auto paid = s.step({}, true);
    CHECK(paid.checkpoint && paid.earned && !paid.message.empty());
    CHECK(!r.jobs.active() && r.jobs.completed == 1 && r.jobs.perfect == 1);
    CHECK(r.player.money > initialMoney && r.player.reputation > 0);
    CHECK(r.story.stage == stage && !r.story.talking);
    expectTarget(s, Guidance::Story, depot);

    // The second board offers an express run. The clock continues on foot.
    selectJob(r.jobs, s.city, r.player, r.cars, 1);
    arriveByCar(s, s.destination().pos);
    CHECK(s.step({}, true).checkpoint);
    const float allowance = r.jobs.remaining;
    CHECK(allowance > 1);
    CHECK(s.step(toggleCar, false).motion.exited);
    CHECK(r.jobs.remaining < allowance);
    CHECK(s.step(toggleCar, false).motion.entered);
    CHECK(validJobs(r.jobs, r.cars));
    r.cars.front().damage = 0.25f;
    s.setPin(station);
    const auto before = r;

    // A nearly expired saved contract must also end on the first frame
    // after loading. Pressing E that frame cannot claim a second fare.
    auto late = before;
    late.jobs.remaining = tick / 2;
    CHECK(validJobs(late.jobs, late.cars));
    s.resume(std::move(late));
    const auto expired = s.step({}, true);
    CHECK(!r.jobs.active() && expired.checkpoint && !expired.earned);
    CHECK(!expired.message.empty() && r.player.money == before.player.money);
    CHECK(r.jobs.completed == before.jobs.completed);

    s.resume(before);
    s.returnToDepot();
    atDepot(s);
    CHECK(r.ticks == before.ticks && r.story.stage == before.story.stage);
    CHECK(r.player.money == before.player.money && r.player.reputation == before.player.reputation);
    CHECK(r.jobs.completed == 1 && r.jobs.board == before.jobs.board + 1);
    CHECK(r.jobs.discoveries == before.jobs.discoveries);
    CHECK(r.cars.front().damage == 0.25f && distance(r.cars.front().pos, bay) < 0.01f);
    expectTarget(s, Guidance::Story, depot);
    s.step({}, true);
    CHECK(r.story.talking);
}

void resumeInTraffic() {
    Session s;
    CHECK(!s.life.people.empty() && !s.life.traffic.empty());
    const auto traffic = s.life.traffic.front();
    const auto pedestrian = s.life.people.front();
    Run saved = s.run;
    saved.ticks = 60 * 270;
    saved.pin = s.city.at(Site::Clinic).pos;
    saved.player.pos = pedestrian.pos;
    saved.cars.front().pos = traffic.pos;
    saved.cars.front().yaw = traffic.yaw;
    s.resume(saved);
    CHECK(s.run.seconds() == 270 && s.run.pin);
    expectTarget(s, Guidance::Pin, *saved.pin);
    for (const auto& car : s.life.traffic)
        CHECK(distance(car.pos, traffic.pos) > 3.8f);
    for (const auto& p : s.life.people)
        CHECK(distance(p.pos, pedestrian.pos) >= 1.0f);
    s.step({}, false);
    CHECK(distance(s.run.player.pos, saved.player.pos) < 0.01f);

    saved.player.car = 0;
    saved.player.pos = traffic.pos;
    saved.player.yaw = traffic.yaw;
    saved.cars.front().parked = false;
    s.resume(saved);
    CHECK(s.run.player.car == 0 && !s.run.cars.front().parked);
    CHECK(s.step({}, false).motion.impact == 0);
    CHECK(distance(s.run.player.pos, traffic.pos) < 0.01f);
    CHECK(s.run.ticks == saved.ticks + 1);
}

void visit(Session& s, Site stop, int reply = 0) {
    auto& r = s.run;
    const Vec marker = s.city.at(stop).pos;
    expectTarget(s, Guidance::Story, marker);
    CHECK(validStory(r.story) && !r.story.talking);
    const int stage = r.story.stage;
    // Load a snapshot at each actual world stop. The session handles E,
    // discoveries and dialogue locking just as it does after a long drive.
    Run saved = r;
    saved.player.pos = marker;
    s.resume(std::move(saved));
    s.setPin(s.city.at(Site::Observatory).pos);
    s.step({}, true);
    CHECK(r.story.talking && !r.pin);
    const auto frozen = r.ticks;
    const auto page = storyTalk(r.story);
    const auto traffic = s.life.traffic.front().pos;
    const auto blocked = s.step(toggleCar, true);
    CHECK(!blocked.motion.entered && !blocked.checkpoint && !blocked.earned);
    CHECK(frozen == r.ticks && distance(traffic, s.life.traffic.front().pos) == 0);
    CHECK(storyTalk(r.story).text == page.text);
    for (int line = 0; r.story.talking; ++line) {
        CHECK(line < 20);
        const auto talk = storyTalk(r.story);
        CHECK(!talk.text.empty());
        if (!talk.choices.empty()) {
            CHECK(reply < static_cast<int>(talk.choices.size()));
            if (stop == Site::Printshop) {
                const int prior = r.player.money;
                advanceStory(r.story, r.player, 0);
                CHECK(r.story.talking && r.story.puzzle && r.player.money == prior);
                CHECK(storyTalk(r.story).text != talk.text);
            }
            const auto pending = storyTalk(r.story);
            s.resume(r);
            CHECK(r.story.talking && storyTalk(r.story).choices == talk.choices);
            CHECK(storyTalk(r.story).text == pending.text);
        }
        advanceStory(r.story, r.player, talk.choices.empty() ? 0 : reply);
    }
    CHECK(r.story.stage != stage && validStory(r.story));
    CHECK(validJobs(r.jobs, r.cars));
}

void storyline() {
    Session s;
    // Follow a complete route through both investigations to the open register.
    visit(s, Site::Depot);
    visit(s, Site::Fountain);
    visit(s, Site::Mosque);
    visit(s, Site::Bakery);
    visit(s, Site::Fountain, 1);
    visit(s, Site::Printshop, 2);
    visit(s, Site::Depot);
    const auto evidence = s.run.story.marks;
    const auto money = s.run.player.money;
    CHECK(evidence != 0 && money > 120);
    s.returnToDepot();
    atDepot(s);
    CHECK(s.run.story.marks == evidence && s.run.player.money == money);
    visit(s, Site::Archive);
    visit(s, Site::Library, 1);
    visit(s, Site::TeaHouse);
    visit(s, Site::Warehouse);
    visit(s, Site::Pier);
    visit(s, Site::Bridge);
    visit(s, Site::Council, 1);
    visit(s, Site::Terminal);
    visit(s, Site::Lighthouse);
    visit(s, Site::Museum, 2);
    visit(s, Site::Station);
    visit(s, Site::Warehouse);
    visit(s, Site::Mosque);
    visit(s, Site::Depot);
    visit(s, Site::Depot, 2);
    visit(s, Site::Council, 1);
    visit(s, Site::Council);
    visit(s, Site::Archive);
    visit(s, Site::Fountain);
    visit(s, Site::Depot);
    CHECK(s.run.story.ending == 1 && !s.destination().active);
    const auto earned = s.run.player.money;
    s.step({}, true);
    CHECK(!s.run.story.talking && s.run.player.money == earned);
    // The board remains usable after the credits.
    selectJob(s.run.jobs, s.city, s.run.player, s.run.cars, 0);
    expectTarget(s, Guidance::Job, s.city.at(Site::Depot).pos);
    s.start();
    atDepot(s);
    CHECK(!s.run.story.ending && s.run.story.stage == 0 && !s.run.jobs.discoveries);
}

void weather() {
    const auto afternoon = conditions(0);
    CHECK(afternoon.night == 0 && afternoon.rain == 0 && afternoon.wet == 0);
    CHECK(conditions(60).dusk > afternoon.dusk);
    CHECK(conditions(270).night == 1 && conditions(270).rain > 0.5f);
    CHECK(conditions(350).rain == 0 && conditions(350).wet > 0);
    CHECK(conditions(500).wet == 0);
    CHECK(conditions(840).rain > conditions(270).rain);
    CHECK(conditions(1170).night == 0 && conditions(1170).dusk == 0);
    CHECK(conditions(1440).dusk == afternoon.dusk);
    for (int i = 0; i < 2880; ++i) {
        const auto now = conditions(static_cast<float>(i));
        for (float amount : {now.dusk, now.night, now.rain, now.wet})
            CHECK(amount >= 0 && amount <= 1);
        CHECK(now.wet >= now.rain);
    }
}

} // namespace

void testSession() {
    driveAndRestart();
    pinsAndTrail();
    contractsAndRecovery();
    resumeInTraffic();
    storyline();
    weather();
}
