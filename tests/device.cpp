#include "check.hpp"
#include "safira/audio.hpp"
#include "safira/session.hpp"
#include <raylib.h>

#include <atomic>
#include <chrono>
#include <iostream>
#include <thread>

namespace {

// Observe raylib's final stereo mix before the ALSA null device discards it.
// The device thread only publishes counters. All assertions run on the caller.
struct Monitor {
    using Count = std::uint64_t;
    inline static std::atomic<Count> total{}, audible{}, quiet{};
    inline static std::atomic<bool> invalid{};

    static void observe(void* data, unsigned int frames) {
        const auto* samples = static_cast<const float*>(data);
        bool signal = false;
        for (unsigned int i = 0; i < 2u*frames; ++i) {
            if (!std::isfinite(samples[i])) invalid.store(true);
            if (std::abs(samples[i]) > 0.0001f) signal = true;
        }
        if (signal) {
            quiet.store(0);
            audible.fetch_add(frames);
        } else {
            quiet.fetch_add(frames);
        }
        total.fetch_add(frames);
    }

    Monitor() {
        total.store(0);
        audible.store(0);
        quiet.store(0);
        invalid.store(false);
        AttachAudioMixedProcessor(observe);
    }
    ~Monitor() { DetachAudioMixedProcessor(observe); }

    template<typename Predicate>
    void wait(const char* stage, Predicate complete) const {
        using namespace std::chrono;
        const auto deadline = steady_clock::now() + seconds(4);
        while (!complete()) {
            if (steady_clock::now() >= deadline)
                throw std::runtime_error(std::string("Timed out waiting for ") + stage);
            std::this_thread::sleep_for(milliseconds(2));
        }
        CHECK(!invalid.load());
    }
};

void update(safira::Audio& output, safira::Session& game, safira::Controls input,
            bool paused = false) {
    const auto event = paused ? safira::Event{} : game.step(input, false);
    const float time = game.run.seconds();
    output.update(game.run.player, game.run.cars, game.life, input, event.motion,
                  safira::conditions(time).wet, time, safira::tick, paused);
}

void exercise(safira::Audio& output, safira::Session& game) {
    using safira::Cue;
    Monitor mix;
    safira::Controls drive;
    drive.enter = true;
    update(output, game, drive);
    drive.enter = false;
    drive.horn = true;
    drive.move.y = -1;
    for (int i = 0; i < 20; ++i) update(output, game, drive);
    mix.wait("the street mix", [&] { return mix.audible.load() >= 4096; });

    output.setVolume(0);
    mix.wait("the mute fade", [&] { return mix.quiet.load() >= 4096; });
    const auto beforeCue = mix.audible.load();
    output.play(Cue::Success);
    update(output, game, drive);
    const auto mutedAt = mix.total.load();
    mix.wait("muted callbacks", [&] { return mix.total.load() >= mutedAt + 8192; });
    CHECK(mix.audible.load() == beforeCue);

    output.setVolume(0.7f);
    mix.wait("volume restoration", [&] { return mix.audible.load() > beforeCue; });
    update(output, game, {}, true);
    mix.wait("the pause fade", [&] { return mix.quiet.load() >= 4096; });
    const auto pausedAt = mix.audible.load();
    output.play(Cue::Message);
    mix.wait("a message while paused", [&] { return mix.audible.load() > pausedAt; });
    CHECK(output.ready());
}

void testDevice() {
    safira::Session game;
    safira::Audio output;
    CHECK(!IsAudioDeviceReady());
    CHECK(!output.init(false));
    output.play(safira::Cue::Click);
    update(output, game, {});
    CHECK(!output.ready() && !IsAudioDeviceReady());

    CHECK(output.init());
    CHECK(output.ready() && IsAudioDeviceReady());
    exercise(output, game);
    output.shutdown();
    output.shutdown();
    CHECK(!output.ready() && !IsAudioDeviceReady());

    // Open a fresh stream on the same wrapper and check the callback again.
    CHECK(output.init());
    {
        Monitor mix;
        output.play(safira::Cue::Notify);
        mix.wait("output after reinitialization", [&] { return mix.audible.load() > 0; });
    }
    CHECK(!output.init(false));
    CHECK(!output.ready() && !IsAudioDeviceReady());
}

} // namespace

int main() {
    try {
        testDevice();
        std::cout << "Audio device smoke test passed\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
