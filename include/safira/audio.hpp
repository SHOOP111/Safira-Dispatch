#pragma once

#include "safira/base.hpp"
#include <memory>

namespace safira {

enum class Cue {
    Click, Back, Notify, Success, Failure, Cash, Repair, Message,
    Shutter, DoorOpen, DoorClose, Discover
};

class Audio {
public:
    Audio();
    ~Audio();
    Audio(const Audio&) = delete;
    Audio& operator=(const Audio&) = delete;

    // Disabled or unavailable output leaves the remaining methods safe to call.
    bool init(bool enabled = true);
    bool ready() const;
    void shutdown();
    void setVolume(float level);
    void play(Cue cue);

    // Update once per display frame. Use real elapsed dt even when paused.
    void update(const Player&, const std::vector<Car>&, const Life&,
                const Controls&, const Motion&, float wet, float seconds,
                float dt, bool paused = false);

private:
    struct Output;
    std::unique_ptr<Output> output_;
    float volume_{1.0f};
};

} // namespace safira
