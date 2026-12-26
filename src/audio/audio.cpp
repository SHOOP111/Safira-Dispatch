#include "mixer.hpp"
#include <raylib.h>
#include <atomic>
#include <utility>

namespace safira {

struct Audio::Output {
    AudioStream stream{};
    bool ownsDevice{};
    std::atomic<float> volume{1.0f};
    sound::Mixer mixer;

    // raylib's stream callback has no user data. Publish one output while the
    // stream exists and detach the callback before releasing its storage.
    inline static std::atomic<Output*> active{nullptr};

    struct Packet {
        sound::Scene scene;
        Cue cue{};
        bool isCue{};
    };
    std::array<Packet, 128> queue{};
    std::atomic<std::size_t> writer{}, reader{};

    // The game thread is the sole producer. A stalled device must never
    // stall the simulation, even if it stops consuming packets completely.
    void push(const Packet& packet) {
        const auto slot = writer.load(std::memory_order_relaxed);
        const auto next = (slot+1)%queue.size();
        if (next == reader.load(std::memory_order_acquire)) return;
        queue[slot] = packet;
        writer.store(next, std::memory_order_release);
    }

    static void fill(void* data, unsigned int frames) {
        auto* samples = static_cast<float*>(data);
        auto* out = active.load(std::memory_order_acquire);
        if (!out) {
            std::fill_n(samples, 2u*frames, 0.0f);
            return;
        }
        auto slot = out->reader.load(std::memory_order_relaxed);
        const auto end = out->writer.load(std::memory_order_acquire);
        while (slot != end) {
            const auto& packet = out->queue[slot];
            if (packet.isCue) out->mixer.play(packet.cue);
            else out->mixer.setScene(packet.scene);
            slot = (slot+1)%out->queue.size();
        }
        out->reader.store(slot, std::memory_order_release);
        out->mixer.render(samples, frames, out->volume.load(std::memory_order_relaxed));
    }
};

Audio::Audio() = default;
Audio::~Audio() { shutdown(); }

bool Audio::init(bool enabled) {
    shutdown();
    if (!enabled || Output::active.load()) return false;
    auto out = std::make_unique<Output>();
    out->ownsDevice = !IsAudioDeviceReady();
    if (out->ownsDevice) InitAudioDevice();
    if (!IsAudioDeviceReady()) return false;
    out->stream = LoadAudioStream(sound::sampleRate, 32, 2);
    if (!out->stream.buffer) {
        if (out->ownsDevice) CloseAudioDevice();
        return false;
    }
    out->volume.store(volume_);
    output_ = std::move(out);
    Output::active.store(output_.get(), std::memory_order_release);
    SetAudioStreamCallback(output_->stream, Output::fill);
    PlayAudioStream(output_->stream);
    return true;
}

bool Audio::ready() const {
    return output_ && IsAudioDeviceReady();
}

void Audio::shutdown() {
    if (!output_) return;
    if (IsAudioDeviceReady()) {
        StopAudioStream(output_->stream);
        UnloadAudioStream(output_->stream);
        if (output_->ownsDevice) CloseAudioDevice();
    }
    Output::active.store(nullptr, std::memory_order_release);
    output_.reset();
}

void Audio::setVolume(float level) {
    volume_ = std::clamp(level, 0.0f, 1.0f);
    if (output_) output_->volume.store(volume_, std::memory_order_relaxed);
}

void Audio::play(Cue cue) {
    if (output_) output_->push({{}, cue, true});
}

void Audio::update(const Player& player, const std::vector<Car>& cars, const Life& life,
                   const Controls& controls, const Motion& motion, float wet,
                   float seconds, float dt, bool paused) {
    if (output_) {
        output_->push({sound::listen(player, cars, life, controls, motion, wet, seconds, dt, paused)});
    }
}

} // namespace safira
