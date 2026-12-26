#include "check.hpp"
#include "../src/audio/mixer.hpp"
#include "safira/session.hpp"

namespace {

using safira::sound::Mixer;
using safira::sound::Scene;
constexpr unsigned int blockSize = 1024;
using Block = std::array<float, 2*blockSize>;

Block render(Mixer& mixer, float volume = 1) {
    Block samples{};
    mixer.render(samples.data(), blockSize, volume);
    for (float value : samples) CHECK(std::isfinite(value) && std::abs(value) <= 1);
    return samples;
}

float energy(const Block& block, std::size_t channel) {
    float sum = 0;
    for (std::size_t i = channel; i < block.size(); i += 2)
        sum += block[i]*block[i];
    return sum;
}

} // namespace

// Exercise the same renderer used by the raylib callback without an audio device.
void testAudio() {
    using namespace safira;
    using sound::listen;

    const Block silent{};
    for (auto cue : {Cue::Click, Cue::Back, Cue::Notify, Cue::Success, Cue::Failure,
                     Cue::Cash, Cue::Repair, Cue::Message}) {
        Mixer menu;
        CHECK(render(menu) == silent);
        menu.play(cue);
        CHECK(energy(render(menu), 0) > 0.01f);
    }

    // The photo and journal actions can happen while street sounds are paused.
    // Door events have opposite stereo placement and all four tails must end.
    for (auto cue : {Cue::Shutter, Cue::DoorOpen, Cue::DoorClose, Cue::Discover}) {
        Mixer effects;
        effects.play(cue);
        float left = 0, right = 0;
        for (int i = 0; i < 30; ++i) {
            const Block block = render(effects);
            left += energy(block, 0);
            right += energy(block, 1);
        }
        CHECK(left > 0.01f && right > 0.01f);
        if (cue == Cue::DoorOpen) CHECK(left > right);
        if (cue == Cue::DoorClose) CHECK(right > left);
        if (cue == Cue::Shutter || cue == Cue::Discover) CHECK(left == right);
        CHECK(render(effects) == silent);
    }

    Player player;
    player.pos = {grid(5), extent-1};
    const Scene coast = listen(player, {}, {}, {}, {}, 0, 0, tick, false);
    CHECK(coast.sea > 0.9f && coast.night < 0.01f && coast.rain == 0);
    player.pos = {grid(5), grid(5)};
    const Scene storm = listen(player, {}, {}, {}, {}, 0.72f, 270, tick, false);
    CHECK(storm.sea == 0 && storm.night > 0.9f && storm.rain > 0.7f);
    const Scene damp = listen(player, {}, {}, {}, {}, conditions(350).wet, 350, tick, false);
    CHECK(damp.wet > 0 && damp.rain == 0);

    Life city;
    Car other;
    other.pos = player.pos + Vec{5, 0};
    other.vel = {-11, 0};
    city.traffic.push_back(other);
    const auto passing = listen(player, {}, city, {}, {}, 0, 0, tick, false);
    CHECK(passing.traffic.front().pan > 0);
    city.traffic.front().vel = {11, 0};
    const auto leaving = listen(player, {}, city, {}, {}, 0, 0, tick, false);
    CHECK(leaving.traffic.front().pitch < passing.traffic.front().pitch);
    Mixer traffic;
    traffic.setScene(passing);
    for (int i = 0; i < 7; ++i) render(traffic);
    const auto east = render(traffic);
    CHECK(energy(east, 1) > energy(east, 0));

    // A heel strike only sounds when crossing to the opposite foot.
    Mixer walk, still;
    walk.setScene(damp);
    still.setScene(damp);
    CHECK(render(walk) == render(still));
    player.vel = {4, 0};
    player.stride = pi/4;
    walk.setScene(listen(player, {}, {}, {}, {}, damp.wet, 350, tick, false));
    CHECK(render(walk) == render(still));
    player.stride = pi*0.55f;
    walk.setScene(listen(player, {}, {}, {}, {}, damp.wet, 350, tick, false));
    CHECK(render(walk) != render(still));

    // Mix hot simultaneous sources, including short button taps, through
    // the soft limiter. Check all six engine voices and their reverse gears.
    Mixer road;
    std::vector<Car> cars(1);
    player.car = 0;
    Controls control;
    control.move.y = -1;
    Motion motion;
    motion.impact = motion.skid = 1;
    std::array<Block, static_cast<int>(Model::Count)> engines{};
    for (int i = 0; i < static_cast<int>(Model::Count); ++i) {
        cars[0].model = static_cast<Model>(i);
        Mixer solo;
        cars[0].damage = 0;
        cars[0].vel = {9, 0};
        control.horn = false;
        solo.setScene(listen(player, cars, {}, control, {}, 0, 0, tick, false));
        engines[i] = render(solo);
        for (int prev = 0; prev < i; ++prev) CHECK(engines[i] != engines[prev]);
        control.horn = true;
        cars[0].damage = 1;
        cars[0].vel = {27, 0};
        road.setScene(listen(player, cars, city, control, motion, 1, 820, tick, false));
        road.play(Cue::Success);
        for (int n = 0; n < 10; ++n) CHECK(energy(render(road), 0) > 0.01f);
        cars[0].vel = {-7, 0};
        const auto reverse = listen(player, cars, city, {}, {}, 0, 0, tick, false);
        CHECK(reverse.reverse && !reverse.horn);
        road.setScene(reverse);
        render(road);
    }
    for (int i = 0; i < 5; ++i) render(road, 0);
    CHECK(render(road, 0) == silent);
    CHECK(render(road) != silent);
    road.setScene(listen(player, cars, city, control, motion, 1, 820, tick, true));
    for (int i = 0; i < 35; ++i) render(road);
    CHECK(render(road) == silent);
    road.play(Cue::Back);
    CHECK(render(road) != silent);
}
