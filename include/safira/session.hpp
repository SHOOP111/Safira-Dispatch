#pragma once

#include "safira/jobs.hpp"
#include "safira/story.hpp"

#include <optional>

namespace safira {

constexpr float tick = 1.0f / 60.0f;

// Persistent data. Street traffic is transient and restarts at a safe distance.
struct Run {
    Player player;
    std::vector<Car> cars;
    Story story;
    Jobs jobs;
    std::optional<Vec> pin;
    std::uint64_t ticks{};
    float seconds() const { return static_cast<float>(ticks / 60.0); }
};

struct Weather {
    float night{}, wet{}, rain{}, dusk{};
};
Weather conditions(float seconds);

struct Event {
    Motion motion;
    std::string message;
    bool checkpoint{}, earned{};
};

struct Session {
    City city{makeCity()};
    Run run;
    Life life;
    Session();
    void start();
    void resume(Run state);
    void returnToDepot();
    Event step(const Controls& input, bool interact);
    Target destination() const;
    void setPin(Vec pos);
};

} // namespace safira
