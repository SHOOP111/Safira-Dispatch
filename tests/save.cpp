#include "check.hpp"
#include "safira/save.hpp"

#include <bit>
#include <chrono>
#include <fstream>
#include <iterator>
#include <limits>
#include <tuple>

namespace {

using namespace safira;
namespace fs = std::filesystem;

struct Scratch {
    fs::path root;
    Scratch() {
        const auto now = std::chrono::steady_clock::now().time_since_epoch().count();
        root = fs::temp_directory_path() / ("safira-save-test-" + std::to_string(now));
        CHECK(fs::create_directory(root));
    }
    ~Scratch() {
        std::error_code ignored;
        fs::remove_all(root, ignored);
    }
};

std::string read(const fs::path& path) {
    std::ifstream input(path, std::ios::binary);
    CHECK(input);
    return {std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>()};
}

void write(const fs::path& path, const std::string& bytes) {
    std::ofstream output(path, std::ios::binary | std::ios::trunc);
    output.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    output.close();
    CHECK(output);
}

auto playerFields(const Player& p) {
    return std::tie(p.pos.x, p.pos.y, p.vel.x, p.vel.y, p.yaw, p.stride, p.car,
                    p.reputation, p.money, p.engine, p.grip, p.armor);
}
auto carFields(const Car& c) {
    return std::tie(c.pos.x, c.pos.y, c.vel.x, c.vel.y, c.roll, c.yaw, c.wheel,
                    c.steer, c.damage, c.model, c.paint, c.parked, c.braking);
}
auto jobFields(const Jobs& j) {
    return std::tie(j.board, j.slot, j.step, j.car, j.remaining, j.startDamage,
                    j.completed, j.perfect, j.discoveries, j.guide, j.library, j.records);
}
auto storyFields(const Story& s) {
    return std::tie(s.stage, s.page, s.flags, s.marks, s.puzzle, s.ending, s.talking);
}

Run roundTrip(const fs::path& path, const Run& original) {
    CHECK(saveRun(path, original));
    const auto restored = loadRun(path);
    CHECK(restored);
    CHECK(restored->ticks == original.ticks);
    CHECK(playerFields(restored->player) == playerFields(original.player));
    CHECK(jobFields(restored->jobs) == jobFields(original.jobs));
    CHECK(storyFields(restored->story) == storyFields(original.story));
    CHECK(restored->cars.size() == original.cars.size());
    for (std::size_t i = 0; i < original.cars.size(); ++i)
        CHECK(carFields(restored->cars[i]) == carFields(original.cars[i]));
    CHECK(bool(restored->pin) == bool(original.pin));
    if (original.pin) CHECK(distance(*restored->pin, *original.pin) == 0);
    const auto w = conditions(restored->seconds());
    const auto v = conditions(original.seconds());
    CHECK(w.night == v.night && w.dusk == v.dusk && w.wet == v.wet && w.rain == v.rain);
    return *restored;
}

void playThrough(const fs::path& path) {
    Session game;
    auto& r = game.run;
    CHECK(!loadRun(path));
    game.resume(roundTrip(path, r));
    CHECK(beginStory(r.story, game.city, r.player));
    for (int i = 0; storyTalk(r.story).choices.empty(); ++i) {
        CHECK(i < 10);
        advanceStory(r.story, r.player);
    }
    const auto decision = storyTalk(r.story);
    game.resume(roundTrip(path, r));
    CHECK(storyTalk(r.story).text == decision.text && storyTalk(r.story).choices == decision.choices);
    advanceStory(r.story, r.player, 0);
    CHECK(!r.story.talking && validStory(r.story));

    r.jobs.board = 1;
    r.jobs.completed = 8;
    r.jobs.perfect = 5;
    r.jobs.library = 3;
    r.jobs.records = {77.375f, 68.5f, 0};
    r.jobs.discoveries = 1u << static_cast<int>(Site::Museum);
    selectJob(r.jobs, game.city, r.player, r.cars, 1);
    r.player.car = 0;
    auto& car = r.cars[0];
    car.parked = false;
    r.player.pos = car.pos = game.destination().pos;
    car.damage = 0.125f;
    updateJobs(r.jobs, game.city, r.player, r.cars, tick, true);
    CHECK(r.jobs.step == 1 && r.jobs.remaining > 0);
    r.player.pos = car.pos = {grid(6), grid(7)};
    car.braking = true;
    car.steer = -0.35f;
    car.roll = 0.07f;
    car.wheel = -1.234f;
    car.damage = 0.133f;
    r.cars.back().damage = 1;
    r.player.vel = car.vel = {2.5f, -3.25f};
    r.player.yaw = car.yaw = -0.65f;
    r.player.stride = 0.5f;
    r.player.reputation = 23;
    r.player.money = 1547;
    r.player.engine = 3;
    r.player.grip = 2;
    r.player.armor = 1;
    r.ticks = 253 * 60 + 7;
    CHECK(conditions(r.seconds()).rain > 0);
    updateJobs(r.jobs, game.city, r.player, r.cars, 2.75f, false);
    game.setPin(game.city.at(Site::Stadium).pos);
    CHECK(r.pin);
    const auto timer = r.jobs.remaining;
    const auto marker = jobTarget(r.jobs, game.city);
    game.resume(roundTrip(path, r));
    CHECK(r.jobs.remaining == timer);
    CHECK(game.destination().title == "Map pin");
    r.pin.reset();
    CHECK(distance(game.destination().pos, marker.pos) == 0);
    auto& vehicle = r.cars[r.player.car];
    r.player.vel = vehicle.vel = {};
    r.player.pos = vehicle.pos = marker.pos;
    updateJobs(r.jobs, game.city, r.player, r.cars, tick, true);
    CHECK(!r.jobs.active() && r.jobs.completed == 9 && r.player.money > 1547);
    selectJob(r.jobs, game.city, r.player, r.cars, 8);
    CHECK(r.jobs.guide > 0);
    r.ticks = (1ull << 32) + 37;
    game.resume(roundTrip(path, r));
    CHECK(!r.pin && r.jobs.guide > 0);
}

void preserveSlot(const fs::path& file) {
    Session game;
    const auto& original = game.run;
    CHECK(saveRun(file, original));
    const auto expected = read(file);
    auto reject = [&](const Run& bad) {
        CHECK(!saveRun(file, bad));
        CHECK(read(file) == expected);
        CHECK(loadRun(file));
    };
    auto r = original;
    r.player.money = -1;
    reject(r);
    r = original;
    r.player.car = static_cast<int>(r.cars.size());
    reject(r);
    r = original;
    r.player.armor = 4;
    reject(r);
    r = original;
    r.player.vel.y = std::numeric_limits<float>::infinity();
    reject(r);
    r = original;
    r.jobs.slot = -3;
    reject(r);
    r = original;
    r.story.stage = 999;
    reject(r);
    r = original;
    r.pin = Vec{extent + 1, extent};
    reject(r);
    r = original;
    r.cars[0].damage = std::numeric_limits<float>::quiet_NaN();
    reject(r);
    r = original;
    r.cars[0].model = Model::Count;
    reject(r);
    r = original;
    r.cars.clear();
    reject(r);
    r = original;
    r.ticks = std::numeric_limits<std::uint64_t>::max();
    reject(r);

    CHECK(!saveRun(file / "inside.sav", original));
    CHECK(!saveRun(file.parent_path(), original)); // replacement target is a directory
    CHECK(read(file) == expected);
    CHECK(!loadRun(file.parent_path()));
    CHECK(!saveRun({}, original));
    CHECK(!loadRun({}));
}

void putWord(std::string& file, std::size_t index, std::uint32_t word) {
    const auto offset = 4 * index;
    CHECK(offset + 4 <= file.size());
    for (int i = 0; i < 4; ++i)
        file[offset + i] = static_cast<char>((word >> (8 * i)) & 0xffu);
}

// Recompute the CRC independently so malformed fields exercise the decoder
// and semantic checks even when the outer file is perfectly consistent.
void seal(std::string& file) {
    std::uint32_t crc = 0xffffffffu;
    for (std::size_t i = 0; i < file.size() - 4; ++i) {
        crc ^= static_cast<unsigned char>(file[i]);
        for (int bit = 0; bit < 8; ++bit) {
            const auto poly = (crc & 1u) ? 0xedb88320u : 0u;
            crc = poly ^ (crc >> 1);
        }
    }
    putWord(file, file.size() / 4 - 1, ~crc);
}

void corruption(const fs::path& file) {
    Session game;
    CHECK(saveRun(file, game.run));
    const auto original = read(file);
    CHECK(original.size() > 200 && original.substr(0, 4) == "SAFR");
    auto damaged = original;
    seal(damaged);
    CHECK(damaged == original);
    auto reject = [&](const std::string& data) {
        write(file, data);
        CHECK(!loadRun(file));
    };
    reject({});
    reject(original.substr(0, 8));
    reject(original.substr(0, original.size() - 1));
    reject(original.substr(0, original.size() - 4));
    reject(original + "junk");
    reject(std::string(65540, 'x'));
    damaged[damaged.size() / 2] ^= 1;
    reject(damaged);
    auto malformed = [&](std::size_t index, std::uint32_t word) {
        auto bytes = original;
        putWord(bytes, index, word);
        seal(bytes);
        reject(bytes);
    };
    // Word offsets in v1 for a run without a custom map pin.
    malformed(0, 0);             // magic
    malformed(1, 2);             // unsupported version
    malformed(4, 0x7fc00000u);   // NaN position
    malformed(10, 10000);        // car index
    malformed(13, 4);            // engine level
    malformed(16, 1000);         // story stage
    malformed(22, 2);            // invalid boolean
    malformed(24, 8);            // job slot
    malformed(37, 3);            // pin tag
    malformed(38, 0xffffffffu);  // unbounded fleet allocation
    malformed(38, 1);            // unconsumed vehicles
    malformed(48, 100);          // vehicle model
    damaged = original.substr(0, 160);
    seal(damaged);
    reject(damaged);
    roundTrip(file, game.run);
}

} // namespace

void testSave() {
    Scratch out;
    const auto slot = out.root / "saved games" / fs::path{u8"سفيرة.sav"};
    playThrough(slot);
    preserveSlot(slot);
    corruption(slot);
    for (const auto& entry : fs::directory_iterator(slot.parent_path())) CHECK(entry.path() == slot);
    for (const auto& entry : fs::directory_iterator(out.root)) CHECK(entry.path() == slot.parent_path());
}
