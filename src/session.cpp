#include "safira/session.hpp"
#include "safira/life.hpp"

#include <utility>

namespace safira {
namespace {

float ramp(float lo, float hi, float x) {
    const float t = std::clamp((x-lo)/(hi-lo), 0.0f, 1.0f);
    return t*t*(3-2*t);
}

float storm(float start, float end, float t, float tail) {
    return ramp(start, start+16, t)*(1-ramp(end, end+tail, t));
}

} // namespace

Weather conditions(float seconds) {
    const float hour = std::fmod(990.0f+seconds, 1440.0f)/60.0f;
    const float night = 1-ramp(4.8f,7.1f,hour)+ramp(17.65f,19.95f,hour);
    const float dusk = ramp(15.0f,17.5f,hour)*(1-ramp(17.5f,19.3f,hour)) +
                       ramp(5.0f,6.4f,hour)*(1-ramp(6.4f,8.0f,hour));
    // The shower pattern drifts against the solar day. Roads stay slick
    // after the last drops and the driving model follows that same curve.
    const float t = std::fmod(seconds, 1097.0f);
    auto rain = [t](float tail) {
        return 0.72f*storm(228,318,t,tail) + storm(779,895,t,tail);
    };
    return {night, rain(92), rain(13), dusk};
}

Session::Session() { start(); }

void Session::start() {
    Run initial;
    initial.cars = parkCars(city);
    initial.player.pos = city.at(Site::Depot).pos;
    initial.player.yaw = -pi*0.5f;
    resume(std::move(initial));
}

void Session::resume(Run state) {
    run = std::move(state);
    life = {};
    populate(city, life, run.player, run.cars);
}

void Session::returnToDepot() {
    auto& p = run.player;
    auto& j = run.jobs;
    if (j.active()) selectJob(j, city, p, run.cars, 2);
    j.guide = -1;
    run.pin.reset();
    auto fleet = parkCars(city);
    for (std::size_t i=0; i<std::min(fleet.size(),run.cars.size()); ++i)
        fleet[i].damage = run.cars[i].damage;
    run.cars = std::move(fleet);
    p.car = -1;
    p.pos = city.at(Site::Depot).pos;
    p.vel = {};
    p.yaw = -pi*0.5f;
    p.stride = 0;
    life = {};
    populate(city, life);
}

Event Session::step(const Controls& input, bool interact) {
    Event e;
    if (run.story.talking) return e;
    auto& p = run.player;
    ++run.ticks;
    const float seconds = run.seconds();
    live(city, life, p, run.cars, seconds, tick, p.car >= 0 && input.horn);
    e.motion = movePlayer(city, p, run.cars, life, input, conditions(seconds).wet, tick);
    if (run.pin && distance(*run.pin, p.pos) < 4.0f) {
        run.pin.reset();
        e.message = "Map pin reached";
    }

    const int before = p.money;
    const bool onDuty = run.jobs.active();
    const int previousStep = run.jobs.step;
    const auto discovered = run.jobs.discoveries;
    auto result = updateJobs(run.jobs, city, p, run.cars, tick, interact && onDuty);
    if (!result.empty()) {
        e.message = std::move(result);
        e.earned = p.money > before;
        e.checkpoint = onDuty != run.jobs.active() || previousStep != run.jobs.step ||
                       discovered != run.jobs.discoveries;
    }
    if (interact && !onDuty && lengthSq(p.vel)<=16.0f && beginStory(run.story, city, p)) {
        run.pin.reset();
        e.message.clear();
    }
    return e;
}

Target Session::destination() const {
    if (run.pin) return {*run.pin, "Map pin", "Right-click the map to clear", true, Guidance::Pin};
    auto job = jobTarget(run.jobs,city);
    if (run.jobs.car >= 0 && run.player.car != run.jobs.car)
        return {run.cars.at(run.jobs.car).pos, "Return to your car", job.detail, true, Guidance::Job};
    job.guidance = Guidance::Job;
    return job.active ? job : storyTarget(run.story,city);
}

void Session::setPin(Vec pos) {
    // Only a point that can be reached on foot should become a waypoint.
    pos.x = std::clamp(pos.x,1.0f,extent-1);
    pos.y = std::clamp(pos.y,1.0f,extent-1);
    if (!clear(city,pos,0.55f)) {
        for (int r=1; r<=48; ++r) {
            for (int k=0;k<32;++k) {
                const Vec candidate = pos + direction(2*pi*k/32)*static_cast<float>(r);
                if (clear(city,candidate,0.55f)) {
                    run.pin=candidate;
                    return;
                }
            }
        }
        return;
    }
    run.pin=pos;
}

} // namespace safira
