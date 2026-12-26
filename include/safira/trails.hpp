#pragma once

#include "safira/base.hpp"

namespace safira {

struct View;

class Trails {
public:
    void reset();
    void advance(const Player&, const std::vector<Car>&, const Motion&, float wet, float dt);
    void draw(const View&) const;

private:
    struct Axle {
        Vec center{}, side{};   // side spans from the axle center to the right hub
        float ink{};
    };
    struct Track {
        Axle from{}, to{};
        float halfWidth{}, age{}, life{};
        bool paved{};
    };
    enum class Kind { Dust, Smoke, Mist, Drop, Spark };
    struct Fleck {
        Kind kind{};
        Vec pos{}, vel{};
        float height{}, rise{}, size{}, opacity{}, age{}, life{};
    };

    float random();
    Fleck& spawn(Kind, Vec pos, Vec velocity);
    void age(float dt, float wet);
    void sparks(const Car&, float strength);
    void plume(const Car&, Vec axle, Vec side, float wet, float skid, float dt);

    std::array<Track, 360> tracks_{};
    std::array<Fleck, 128> flecks_{};
    std::size_t nextTrack_{}, count_{}, trackCount_{};
    std::uint32_t seed_{0x986147u};
    int car_{-1};
    Vec lastPos_{}, lastVel_{};
    Axle lastAxle_{};
    float spray_{}, dust_{}, cooldown_{};
};

} // namespace safira
