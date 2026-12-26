#pragma once

#include "safira/audio.hpp"

namespace safira::sound {

constexpr int sampleRate = 48000;

// A copy of what the listener can hear. No game objects cross the thread boundary.
struct Passing {
    float pan{}, level{}, pitch{}, tires{};
};
struct Scene {
    bool paused{true}, leftFoot{}, hardGround{};
    bool entered{}, exited{}, horn{}, reverse{};
    int car{-1};
    Model model{Model::Compact};
    float dt{}, wet{}, rain{}, sea{}, night{}, trees{}, industrial{};
    float speed{}, fraction{}, throttle{}, damage{}, skid{}, impact{};
    std::array<Passing, 4> traffic{};
};

Scene listen(const Player&, const std::vector<Car>&, const Life&, const Controls&,
             const Motion&, float wet, float seconds, float dt, bool paused);

// Pure synthesis, shared by the device callback and the offline audio tests.
class Mixer {
public:
    Mixer();
    ~Mixer();
    void setScene(const Scene&);
    void play(Cue);
    void render(float* stereo, unsigned int frames, float volume);

private:
    struct State;
    std::unique_ptr<State> state_;
};

} // namespace safira::sound
