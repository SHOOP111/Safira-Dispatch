#include "check.hpp"
#include "safira/save.hpp"

#include <chrono>
#include <tuple>
#include <utility>

namespace {
using namespace safira;
namespace fs = std::filesystem;

struct TestSlot {
    fs::path folder, file;
    TestSlot() {
        const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
        folder = fs::temp_directory_path() / ("safira-drive-" + std::to_string(stamp));
        file = folder / "checkpoint.sav";
        CHECK(fs::create_directory(folder));
    }
    ~TestSlot() {
        std::error_code error;
        fs::remove(file, error);
        fs::remove(folder, error);
    }
};

void sameVector(Vec a, Vec b) {
    CHECK(a.x == b.x && a.y == b.y);
}

void sameCar(const Car& a, const Car& b) {
    sameVector(a.pos, b.pos);
    sameVector(a.vel, b.vel);
    CHECK(a.yaw == b.yaw && a.steer == b.steer && a.roll == b.roll);
    CHECK(a.damage == b.damage && a.wheel == b.wheel && a.braking == b.braking);
    CHECK(a.parked == b.parked && a.model == b.model && a.paint == b.paint);
}

void sameRun(const Run& a, const Run& b) {
    CHECK(a.ticks == b.ticks && a.pin.has_value() == b.pin.has_value());
    if (a.pin) sameVector(*a.pin, *b.pin);
    const auto wa = conditions(a.seconds()), wb = conditions(b.seconds());
    CHECK(wa.night == wb.night && wa.dusk == wb.dusk && wa.wet == wb.wet && wa.rain == wb.rain);
    const auto player = [](const Player& p) {
        return std::tie(p.pos.x, p.pos.y, p.vel.x, p.vel.y, p.yaw, p.stride, p.car,
                        p.money, p.reputation, p.engine, p.grip, p.armor);
    };
    const auto story = [](const Story& s) {
        return std::tie(s.stage, s.page, s.flags, s.marks, s.puzzle, s.ending, s.talking);
    };
    const auto jobs = [](const Jobs& j) {
        return std::tie(j.board, j.slot, j.step, j.car, j.remaining, j.startDamage, j.completed,
                        j.perfect, j.discoveries, j.guide, j.library, j.records);
    };
    CHECK(player(a.player) == player(b.player));
    CHECK(story(a.story) == story(b.story));
    CHECK(jobs(a.jobs) == jobs(b.jobs));
    CHECK(a.cars.size() == b.cars.size());
    for (std::size_t i = 0; i < a.cars.size(); ++i) sameCar(a.cars[i], b.cars[i]);
}

void sameStreet(const Life& a, const Life& b) {
    CHECK(a.traffic.size() == b.traffic.size() && a.people.size() == b.people.size());
    for (std::size_t i = 0; i < a.traffic.size(); ++i) sameCar(a.traffic[i], b.traffic[i]);
    for (std::size_t i = 0; i < a.people.size(); ++i) {
        const auto& p = a.people[i];
        const auto& q = b.people[i];
        sameVector(p.pos, q.pos);
        sameVector(p.vel, q.vel);
        CHECK(p.yaw == q.yaw && p.stride == q.stride && p.style == q.style);
    }
}

void prepare(Session& s) {
    // Start before the evening shower. Leave a second vehicle in the next
    // marked bay on the same curb, reachable on foot without crossing a lane.
    auto& r = s.run;
    r.ticks = 211 * 60;
    CHECK(r.cars.size() > 1);
    Car& spare = r.cars.back();
    spare.yaw = r.cars.front().yaw;
    spare.pos = r.cars.front().pos + direction(spare.yaw) * (pitch / 4);
    CHECK(clear(s.city, spare.pos, 2.8f) && onRoad(spare.pos));
    for (const auto& car : r.cars)
        if (&car != &spare) CHECK(distance(car.pos, spare.pos) > 6);
    s.resume(r);
    s.step({}, true);
    CHECK(r.story.talking);
    for (int line = 0; r.story.talking; ++line) {
        CHECK(line < 20);
        advanceStory(r.story, r.player);
    }
    selectJob(r.jobs, s.city, r.player, r.cars, 0);
    CHECK(r.jobs.active());
    s.setPin(s.city.at(Site::Lighthouse).pos);
    CHECK(r.pin);
}

Controls inputFor(const Run& r, int frame) {
    Controls c;
    if (frame == 0) c.enter = true;
    else if (frame < 30) c.move.y = -1;
    else if (frame < 60) c.brake = true;
    else if (frame < 300) {
        if (r.player.car == -1) {
            const auto& spare = r.cars.back();
            const Vec door = spare.pos + right(direction(spare.yaw)) * 1.65f;
            c.move = door - r.player.pos;
            c.sprint = true;
            c.enter = distance(r.player.pos, spare.pos) < 3.25f;
        } else {
            c.brake = true;
            c.enter = r.player.car == 0 && frame % 15 == 0;
        }
    } else if (frame < 3000) {
        // Alternate steering, service braking and backing away. The distance
        // covered depends on intersections, crossings and the weather.
        const int t = (frame - 300) % 600;
        const float sign = ((frame - 300) / 600) % 2 ? 1.0f : -1.0f;
        c.horn = t == 80 || t == 495;
        if (t < 360) {
            c.move.y = -1;
            if (t >= 22 && t < 54) c.move.x = sign * 0.45f;
            if (t >= 85 && t < 111) c.move.x = -sign * 0.38f;
            if (t >= 246 && t < 288) c.move.x = -sign * 0.80f;
        } else if (t >= 485 && t < 555) c.move = {sign * 0.6f, 1};
        else c.brake = true;
    } else if (frame < 3180) c.brake = true;
    else if (r.player.car >= 0) {
        c.enter = frame % 30 == 0;
        c.brake = true;
    } else {
        c.move = direction((frame - 3180) * 0.016f);
        c.sprint = frame % 90 < 50;
    }
    return c;
}

void checkStreet(const Session& s) {
    const auto& life = s.life;
    CHECK(!life.traffic.empty() && life.traffic.size() == life.drivers.size());
    CHECK(!life.people.empty() && life.people.size() == life.walkers.size());
    for (std::size_t i = 0; i < life.traffic.size(); ++i) {
        const auto& d = life.drivers[i];
        const auto& car = life.traffic[i];
        CHECK(d.column >= 0 && d.column <= blocks && d.row >= 0 && d.row <= blocks);
        CHECK(d.heading >= 0 && d.heading < 4 && std::abs(d.turn) <= 1);
        CHECK(std::isfinite(d.progress) && !car.parked);
        CHECK(onRoad(car.pos) && std::isfinite(car.yaw) && length(car.vel) < 25);
    }
    for (const auto& person : life.people) {
        CHECK(clear(s.city, person.pos, 0.1f));
        CHECK(std::isfinite(person.yaw) && std::isfinite(person.stride));
        CHECK(length(person.vel) < 6);
    }
}

void checkPlayer(const Session& s, const Motion& motion) {
    const auto& p = s.run.player;
    CHECK(clear(s.city, p.pos, 0.1f) && std::isfinite(p.yaw));
    CHECK(length(p.vel) < 100 && p.car >= -1 && p.car < static_cast<int>(s.run.cars.size()));
    CHECK(motion.impact >= 0 && motion.impact <= 1 && motion.skid >= 0 && motion.skid <= 1);
    CHECK(!(motion.entered && motion.exited));
    if (p.car >= 0) {
        const auto& car = s.run.cars.at(p.car);
        sameVector(p.pos, car.pos);
        sameVector(p.vel, car.vel);
        CHECK(!car.parked && car.yaw == p.yaw && car.damage >= 0 && car.damage <= 1);
    }
}

} // namespace

void testDurability() {
    using namespace safira;
    TestSlot slot;
    Session game, reference;
    prepare(game);
    const auto start = game.run.ticks;
    const auto fleetSize = game.run.cars.size();
    float walked = 0, driven = 0;
    bool dry = false, raining = false, turned = false, crossed = false, droveSpare = false;
    int entries = 0, exits = 0, replay = 0;
    // Keep one uninterrupted stretch longer than a full traffic light cycle.
    // The additional reference frames bring the total to under 4,100 ticks.
    for (int frame = 0; frame < 3600; ++frame) {
        if (frame == 27 || frame == 112 || frame == 349 || frame == 2900 || frame == 3480) {
            const Run snapshot = game.run;
            CHECK(saveRun(slot.file, snapshot));
            auto restored = loadRun(slot.file);
            CHECK(restored);
            game.resume(std::move(*restored));
            sameRun(game.run, snapshot);
            // Both instances rebuild the transient population. Compare the
            // in-memory snapshot against the disk version under equal inputs.
            reference.resume(snapshot);
            sameStreet(game.life, reference.life);
            replay = 75;
        }
        auto& r = game.run;
        const Vec previous = r.player.pos;
        const Controls input = inputFor(r, frame);
        const Event event = game.step(input, frame == 1);
        CHECK(r.ticks == start + frame + 1 && r.cars.size() == fleetSize);
        CHECK(r.jobs.active() && !r.story.talking);
        if (frame == 1) CHECK(r.jobs.step == 1 && r.jobs.car == 0);
        if (r.player.car == static_cast<int>(fleetSize) - 1 && lengthSq(r.player.vel) > 1)
            droveSpare = true;
        checkPlayer(game, event.motion);
        if (event.motion.entered) ++entries;
        else if (event.motion.exited) ++exits;
        else if (r.player.car < 0) walked += distance(previous, r.player.pos);
        else driven += distance(previous, r.player.pos);
        if (frame % 60 == 0) {
            checkStreet(game);
            CHECK(validJobs(r.jobs, r.cars) && validStory(r.story));
            const auto weather = conditions(r.seconds());
            dry |= weather.wet == 0;
            raining |= weather.rain > 0;
            for (const auto& car : game.life.traffic) turned |= std::abs(car.steer) > 0.1f;
            for (const auto& walker : game.life.walkers) crossed |= walker.crossing;
        }
        if (replay > 0) {
            const Event other = reference.step(input, frame == 1);
            CHECK(event.message == other.message && event.earned == other.earned);
            CHECK(event.checkpoint == other.checkpoint && event.motion.hint == other.motion.hint);
            CHECK(event.motion.impact == other.motion.impact && event.motion.skid == other.motion.skid);
            CHECK(event.motion.entered == other.motion.entered && event.motion.exited == other.motion.exited);
            sameRun(r, reference.run);
            if (--replay == 0) sameStreet(game.life, reference.life);
        }
    }
    CHECK(entries >= 2 && exits >= 1 && droveSpare && walked > 6 && driven > 5);
    CHECK(dry && raining && turned && crossed);
    CHECK(saveRun(slot.file, game.run));
    const auto finalSave = loadRun(slot.file);
    CHECK(finalSave);
    sameRun(game.run, *finalSave);
}
