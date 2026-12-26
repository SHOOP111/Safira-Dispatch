#pragma once

#include "safira/base.hpp"

namespace safira {

// Routes and prices are derived from the board number and offer slot. Keep
// this entire record with the player and parked cars when saving a game.
struct Jobs {
    std::uint32_t board{};
    int slot{-1};             // 0..2 board, 3 bookmobile, -1 idle
    int step{};               // 0 awaiting pickup, then the next stop or gate
    int car{-1};              // locked to the pickup vehicle once underway
    float remaining{};        // seconds, only for timed jobs after pickup
    float startDamage{};
    int completed{};
    int perfect{};
    std::uint32_t discoveries{};
    int guide{-1};            // optional city trail pin, expressed as a Site
    int library{};            // bookmobile project milestones, 0..3
    std::array<float, 3> records{}; // best seconds on each street circuit

    bool active() const { return slot >= 0; }
};

struct JobRow {
    std::string title, detail;
    bool enabled{};
};

// Three dispatch slots, three upgrades, repairs, bookmobile and city trail.
// Selecting a row or advancing a job may produce a single notification.
std::vector<JobRow> jobMenu(const Jobs&, const City&, const Player&, const std::vector<Car>&);
std::string selectJob(Jobs&, const City&, Player&, std::vector<Car>&, int row);
Target jobTarget(const Jobs&, const City&);
std::string updateJobs(Jobs&, const City&, Player&, const std::vector<Car>&, float dt, bool interact);

// In addition to bounds checks, reject impossible route or pickup state.
bool validJobs(const Jobs&, const std::vector<Car>&);

} // namespace safira
