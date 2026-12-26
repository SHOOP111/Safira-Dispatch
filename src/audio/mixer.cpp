#include "mixer.hpp"
#include "safira/drive.hpp"
#include "safira/session.hpp"
#include "safira/world.hpp"

namespace safira::sound {
namespace {

constexpr float audioStep = 1.0f/sampleRate;
constexpr int frames(float seconds) { return static_cast<int>(seconds*sampleRate); }
float unitRange(float x) { return std::clamp(x, 0.0f, 1.0f); }
float square(float x) { return x*x; }

// One-pole low pass, also used to ramp parameters between game updates.
struct Filter {
    float y{};
    float operator()(float target, float coefficient) {
        y += coefficient*(target-y);
        if (std::abs(y) < 1.0e-15f) y = 0;
        return y;
    }
};

struct Random {
    std::uint32_t seed{0x627a4581u};
    float next() {
        seed ^= seed << 13;
        seed ^= seed >> 17;
        seed ^= seed << 5;
        return static_cast<float>(seed >> 8)*(1.0f/16777216.0f);
    }
    float noise() { return 2*next()-1; }
};

struct Phase {
    float position{};
    float advance(float frequency) {
        position += audioStep*frequency;
        if (position >= 1) position -= 1;
        return position;
    }
};
float sine(float cycles) { return std::sin((2*pi)*cycles); }

struct Stereo {
    float left{}, right{};
    void add(float signal, float pan = 0) {
        left += signal*(1-0.75f*pan);
        right += signal*(1+0.75f*pan);
    }
};

// Firing rates in Hz. The harmonic balance and idle pulse vary with the
// displacement and cylinder arrangement, including the slower diesel van.
struct Motor {
    float idle, limit, rasp, horn;
};
constexpr std::array<Motor, static_cast<int>(Model::Count)> motors{{
    {22, 158, 0.57f, 452}, {26, 199, 0.32f, 407}, {24, 135, 0.71f, 339},
    {34, 230, 0.49f, 312}, {40, 316, 0.66f, 426}, {25, 175, 0.26f, 372}
}};
const Motor& motor(Model model) {
    const auto index = static_cast<std::size_t>(model);
    return motors[index < motors.size() ? index : 0];
}

} // namespace

Scene listen(const Player& player, const std::vector<Car>& cars, const Life& life,
             const Controls& controls, const Motion& motion, float wet,
             float seconds, float dt, bool paused) {
    Scene s;
    s.paused = paused;
    s.dt = std::clamp(dt, 0.0f, 0.25f);
    if (paused) return s;
    s.wet = unitRange(wet);
    const Weather weather = conditions(seconds);
    s.night = weather.night;
    s.rain = weather.rain;
    s.sea = square(unitRange(1-(extent-player.pos.y)/142));
    const District district = districtAt(player.pos);
    s.trees = district == District::Gardens ? 1.0f : district == District::University ? 0.5f : 0.0f;
    const int column = static_cast<int>(std::floor((player.pos.x-margin)/pitch));
    const int row = static_cast<int>(std::floor((player.pos.y-margin)/pitch));
    if (column >= 0 && row >= 0 && column < blocks && row < blocks && parkBlock(column, row))
        s.trees = 1;
    s.industrial = district == District::Foundry ? 1.0f : 0.0f;
    // In the walking pose, each shoe lands when its cosine lift reaches zero.
    s.leftFoot = std::cos(player.stride) >= 0;
    s.hardGround = onRoad(player.pos);
    s.impact = unitRange(motion.impact);
    s.speed = length(player.vel);
    Vec listenerVelocity = player.vel;
    if (player.car >= 0 && static_cast<std::size_t>(player.car) < cars.size()) {
        const Car& car = cars[player.car];
        s.car = player.car;
        s.model = car.model;
        s.horn = controls.horn;
        s.damage = unitRange(car.damage);
        s.skid = unitRange(motion.skid);
        s.speed = length(car.vel);
        listenerVelocity = car.vel;
        const float forward = dot(car.vel, direction(car.yaw));
        s.reverse = forward < -0.3f;
        const float top = s.reverse ? 8.0f : carSpec(car.model).topSpeed*(1 + 0.06f*player.engine);
        s.fraction = unitRange(s.speed/top);
        s.throttle = car.braking ? 0.0f : unitRange(std::abs(controls.move.y));
    }

    for (const Car& other : life.traffic) {
        const Vec delta = other.pos-player.pos;
        if (lengthSq(delta) > 48*48) continue;
        const float distance = length(delta);
        const float level = square(1-distance/48)/(1+0.055f*distance);
        auto slot = std::min_element(s.traffic.begin(), s.traffic.end(),
            [](const Passing& a, const Passing& b) { return a.level < b.level; });
        if (slot->level >= level) continue;
        const float speed = length(other.vel);
        const float radial = dot(delta, other.vel-listenerVelocity)/std::max(distance, 1.0f);
        const float doppler = std::clamp(1-radial/155, 0.78f, 1.26f);
        *slot = {delta.x/(3+distance), level, (motor(other.model).idle + 5*speed)*doppler,
                 unitRange(speed/11)};
    }
    return s;
}

namespace {

enum class Effect {
    Step, Scuff, Knock, Crunch, Starter, Tap, Chime, Buzz, Tool,
    Gull, Bird, Cricket, Drop, Curtain, Hinge
};

struct Voice {
    Effect effect{};
    int age{}, duration{};
    float gain{}, pitch{}, pan{};
    bool ui{};
    Phase oscillator{};
    Filter body{}, edge{};

    void sample(Stereo& bus, Random& random) {
        const int index = age++;
        if (index < 0) return; // delayed layer of a compound effect
        const float x = static_cast<float>(index)/duration;
        const float t = index*audioStep;
        const float decay = square(1-x);
        const float noise = random.noise();
        float signal{};
        switch (effect) {
        case Effect::Step:
        case Effect::Knock: {
            const float p = pitch*t*(1+0.30f*decay);
            const float thump = 0.65f*sine(p)+0.21f*sine(2.64f*p);
            const float texture = body(noise, effect == Effect::Step ? 0.14f : 0.35f);
            signal = (thump + 1.6f*texture)*decay;
            break;
        }
        case Effect::Scuff:
            signal = (body(noise, 0.45f)-edge.y)*decay;
            edge(body.y, 0.11f);
            break;
        case Effect::Crunch: {
            const float p = pitch*t*(1-0.19f*x);
            const float buckle = sine(2.43f*p) + 0.48f*sine(4.77f*p);
            signal = (1.3f*body(noise, 0.3f) + 0.28f*buckle)*(0.64f+0.36f*sine(33*t))*decay;
            break;
        }
        case Effect::Starter: {
            const float p = oscillator.advance(pitch*(0.65f+1.1f*x));
            signal = (sine(p)+0.48f*sine(3*p)+body(noise, 0.23f)) *
                     (0.63f+0.37f*sine(12*t))*sine(0.5f*x);
            break;
        }
        case Effect::Tap:
            signal = (sine(oscillator.advance(pitch*(1-0.4f*x)))+body(noise, 0.45f))*decay;
            break;
        case Effect::Chime:
            // Inharmonic modes of a small metal disk.
            signal = (0.65f*sine(pitch*t) + 0.29f*sine(pitch*2.37f*t) +
                       0.13f*sine(pitch*4.81f*t)*decay)*decay;
            break;
        case Effect::Buzz: {
            const float p = oscillator.advance(pitch*(1-0.27f*x));
            signal = (sine(p)+0.42f*sine(3*p))*(1-x)*(0.74f+0.26f*sine(26*t));
            break;
        }
        case Effect::Tool:
            signal = (sine(oscillator.advance(pitch*(1+0.65f*x))) +
                      2*body(noise, 0.26f))*square(0.5f+0.5f*sine(35*t))*(1-x);
            break;
        case Effect::Gull: {
            const float contour = 0.94f + 0.23f*sine(0.69f*x) + 0.035f*sine(7*t);
            const float p = oscillator.advance(pitch*contour);
            signal = (sine(p)+0.38f*sine(2*p)+0.19f*sine(3*p))*sine(0.5f*x);
            break;
        }
        case Effect::Bird:
            signal = sine(oscillator.advance(pitch*(1+0.17f*sine(0.8f*x)-0.13f*x)))*sine(0.5f*x);
            break;
        case Effect::Cricket:
            signal = sine(oscillator.advance(pitch))*square(0.5f+0.5f*sine(31*t))*sine(0.5f*x);
            break;
        case Effect::Drop:
            signal = (0.36f*sine(oscillator.advance(pitch*(1+0.95f*x)))+0.73f*noise)*decay;
            break;
        case Effect::Curtain: {
            // The shutter blades drag briefly between the two hard stops.
            const float scrape = noise-body(noise, 0.28f);
            const float spring = sine(oscillator.advance(pitch*(1-0.33f*x)));
            signal = (scrape+0.38f*spring)*decay;
            break;
        }
        case Effect::Hinge: {
            const float pressure = sine(0.5f*x);
            const float friction = body(noise, 0.11f);
            const float p = oscillator.advance(pitch*(1+0.48f*x+0.09f*friction));
            signal = (0.52f*sine(p)+0.26f*sine(3*p)+2*friction)*pressure;
            break;
        }
        }
        bus.add(signal*gain*unitRange(t*1000), pan);
    }
};

struct PassBy {
    Phase motorPhase;
    Filter level, pitch, pan, tires, tireNoise;
    void sample(const Passing& goal, float wet, Random& random, Stereo& bus) {
        if (level.y < 0.0001f) {
            pitch.y = goal.pitch;
            pan.y = goal.pan;
        }
        const float gain = level(goal.level, 0.0007f);
        if (gain < 0.0001f) return;
        const float p = motorPhase.advance(pitch(goal.pitch, 0.0008f));
        const float speed = tires(goal.tires, 0.0007f);
        const float tread = tireNoise(random.noise(), 0.19f+0.13f*wet);
        const float engine = 0.62f*sine(p) + 0.47f*sine(2*p) + 0.21f*sine(5*p);
        const float signal = engine*(0.042f+0.061f*speed) + tread*speed*(0.16f+0.11f*wet);
        bus.add(gain*signal, pan(goal.pan, 0.0008f));
    }
};

struct Engine {
    Motor spec = motors[0];
    Phase firing, squeal, whine, hornLow, hornHigh;
    Filter running, frequency, load, speed, skid, damage, intake, jitter, horn, reverse;
    float rpmTarget{}, shiftCut{};
    int gear{}, hornHold{};

    void set(const Scene& now, const Scene& previous) {
        if (now.car < 0) {
            hornHold = 0;
            return;
        }
        spec = motor(now.model);
        const bool changed = now.car != previous.car || now.reverse != previous.reverse;
        if (changed) gear = 0;
        // Separate upshift and downshift points keep the transmission from
        // chattering when the driver hovers near one shift speed.
        constexpr std::array<float, 5> ratios{0.24f, 0.44f, 0.67f, 0.89f, 1.13f};
        const int oldGear = gear;
        while (gear < 4 && now.fraction > ratios[gear]*(0.85f+0.13f*now.throttle)) ++gear;
        while (gear > 0 && now.fraction < ratios[gear-1]*(0.56f+0.14f*now.throttle)) --gear;
        if (!changed && !now.reverse && oldGear != gear) shiftCut = 1;
        const float revs = now.reverse ? 0.66f*now.fraction : now.fraction/ratios[gear];
        rpmTarget = spec.idle + (spec.limit-spec.idle)*unitRange(0.88f*revs+0.13f*now.throttle);
        if (now.horn) hornHold = frames(0.14f);
    }

    void sample(const Scene& s, float wet, Random& random, Stereo& bus) {
        const float level = running(s.car >= 0 ? 1.0f : 0.0f, 0.00045f);
        if (level < 0.0001f) return;
        const float pedal = load(s.throttle, 0.0005f);
        const float wear = damage(s.damage, 0.0003f);
        const float rolling = speed(unitRange(s.speed/24), 0.00055f);
        const float throttleCut = 1-0.57f*shiftCut;
        shiftCut = std::max(0.0f, shiftCut-7*audioStep);
        // One revolution of the oscillator spans two successive firings.
        // The weaker half-order and the intake flutter break up the even buzz.
        const float flutter = jitter(random.noise(), 0.0016f);
        const float hz = frequency(rpmTarget, 0.00034f)*(1+flutter*(0.21f+wear));
        const float p = firing.advance(0.5f*hz);
        const float pulse = sine(2*p);
        const float air = intake(random.noise(), 0.12f);
        const float exhaust = 0.18f*sine(p) + 0.64f*pulse + 0.47f*sine(4*p)
                           + spec.rasp*(0.52f*sine(6*p)+0.24f*sine(10*p));
        const float rattle = square(square(0.5f+0.5f*pulse))*wear;
        float engine = exhaust*(0.066f+0.091f*pedal+0.036f*rolling)*throttleCut;
        engine += air*(0.045f*pedal+0.27f*rattle);
        engine += 0.043f*reverse(s.reverse ? 1.0f : 0.0f, 0.0008f)*rolling*
                  sine(whine.advance(295+1850*rolling));

        const float slide = skid(s.skid, s.skid > skid.y ? 0.0021f : 0.00032f);
        const float tire = squeal.advance(540+345*rolling+160*slide+500*flutter);
        engine += slide*((0.115f-0.069f*wet)*(sine(tire)+0.39f*sine(2*tire)) + 0.38f*air);

        const bool held = s.horn || hornHold > 0;
        if (hornHold > 0) --hornHold;
        const float pressure = horn(held ? 1.0f : 0.0f, held ? 0.0045f : 0.0011f);
        const float h = hornLow.advance(spec.horn*(0.96f+0.04f*pressure));
        const float k = hornHigh.advance(spec.horn*1.191f);
        engine += 0.126f*pressure*(sine(h)+sine(k)+0.35f*sine(2*h)+0.23f*sine(3*k));
        bus.add(level*engine);
    }
};

struct Air {
    Filter bass, low, mid, high;
    float sample(float noise, float wind, float surf, float rain, float wet, float road) {
        const float city = low(noise, 0.018f)-bass(noise, 0.0018f);
        const float rush = mid(noise, 0.12f)-low.y;
        const float hiss = high(noise, 0.58f)-mid.y;
        return city*(wind + 0.26f*surf+0.17f*road)
             + rush*(0.015f+0.12f*surf+0.12f*rain+0.17f*road)
             + hiss*(0.024f*surf+0.056f*rain+road*(0.032f+0.081f*wet));
    }
};

struct Atmosphere {
    Air left, right;
    Filter rain, wet, sea, night, industrial, road;
    Phase gust, swell, coast, factory;
    Stereo sample(const Scene& s, Random& random) {
        const float shower = rain(s.rain, 0.00017f);
        const float surface = wet(s.wet, 0.00017f);
        const float dark = night(s.night, 0.00012f);
        const float roadNoise = road(s.car < 0 ? 0.0f : unitRange(s.speed/27), 0.00045f);
        const float wind = 0.165f-0.058f*dark+0.038f*sine(gust.advance(0.079f));
        const float tide = sea(s.sea, 0.00024f)*(0.72f+0.21f*sine(swell.advance(0.181f))
                                                 +0.14f*sine(coast.advance(0.117f)));
        Stereo bus{left.sample(random.noise(), wind, tide, shower, surface, roadNoise),
                   right.sample(random.noise(), wind, tide, shower, surface, roadNoise)};
        const float machinery = factory.advance(49.8f);
        bus.add(industrial(s.industrial, 0.00012f)*0.012f*(sine(machinery)+sine(2*machinery)));
        return bus;
    }
};

// Two short, damped street reflections sent to opposite ears.
template<std::size_t Length>
struct Reflection {
    std::array<float, Length> delay{};
    std::size_t at{};
    Filter wall;
    float sample(float input) {
        const float echo = wall(delay[at], 0.24f);
        delay[at] = input + 0.23f*echo;
        if (++at == Length) at = 0;
        return 0.14f*echo;
    }
};

float limit(float sample) {
    const float amplitude = std::abs(sample);
    if (amplitude < 0.7f) return sample;
    return std::copysign(1-0.09f/(amplitude-0.4f), sample);
}

} // namespace

struct Mixer::State {
    Random noise, events{0x6d4b3f27u};
    Scene scene;
    std::array<Voice, 28> voices{};
    std::array<PassBy, 4> passers{};
    Atmosphere atmosphere;
    Engine engine;
    Reflection<1667> west;
    Reflection<2321> east;
    Filter world, master;
    float collisionWait{};
    int gullWait{frames(0.6f)}, birdWait{frames(1.4f)}, insectWait{frames(0.5f)}, dropWait{};

    // Fixed voice pool. Dense rain or repeated menu clicks may evict a faint
    // tail, but scheduling an effect never allocates or waits on the game.
    void start(Effect effect, float gain, float pitch, float seconds,
               float pan = 0, float delay = 0, bool ui = false) {
        Voice* slot = &voices.front();
        float lowest = 100;
        for (auto& v : voices) {
            if (v.age >= v.duration) {
                slot = &v;
                break;
            }
            const float remaining = 1-unitRange(static_cast<float>(v.age)/v.duration);
            const float priority = v.gain*remaining*(v.ui ? 1.5f : 1);
            if (priority < lowest) {
                lowest = priority;
                slot = &v;
            }
        }
        *slot = {effect, -frames(delay), frames(seconds), gain, pitch, pan, ui};
    }

    void environment() {
        const float clear = 1-0.87f*scene.rain;
        const float sun = 1-scene.night;
        if (--gullWait <= 0) {
            gullWait = frames(3.2f+events.next()*5.2f);
            if (scene.sea > 0.06f && sun > 0.05f) {
                const float level = 0.055f*clear*scene.sea*sun;
                const float pan = events.noise()*0.74f;
                const float pitch = 700+140*events.noise();
                start(Effect::Gull, level, pitch, 0.43f, pan);
                start(Effect::Gull, level*0.65f, pitch*1.07f, 0.29f, pan*0.86f, 0.53f);
            }
        }
        if (--birdWait <= 0) {
            birdWait = frames(2.1f+events.next()*5.9f);
            if (scene.trees > 0 && sun > 0.05f) {
                const float level = 0.024f*scene.trees*sun*clear;
                const float pan = events.noise()*0.88f;
                const float pitch = 2150+620*events.noise();
                start(Effect::Bird, level, pitch, 0.14f, pan);
                start(Effect::Bird, level*0.74f, pitch*1.14f, 0.073f, pan, 0.18f);
                start(Effect::Bird, level*0.5f, pitch*0.92f, 0.082f, pan, 0.29f);
            }
        }
        if (--insectWait <= 0) {
            insectWait = frames(0.54f+events.next()*1.6f);
            if (scene.night > 0.05f) {
                const float level = (0.009f+0.011f*scene.trees)*scene.night*clear;
                start(Effect::Cricket, level, 3690+450*events.noise(), 0.24f, events.noise());
            }
        }
        if (--dropWait <= 0) {
            dropWait = frames(0.027f+events.next()*(0.21f-0.15f*scene.rain));
            if (scene.rain > 0.02f) {
                start(Effect::Drop, scene.rain*(0.023f+0.041f*events.next()),
                      620+1740*events.next(), 0.045f, events.noise());
            }
        }
    }

    void move(const Scene& s) {
        if (!s.paused) {
            collisionWait = std::max(0.0f, collisionWait-s.dt);
            if (s.impact > 0 && collisionWait <= 0) {
                const float gain = 0.12f+0.32f*s.impact;
                const float pan = 0.31f*events.noise();
                start(Effect::Knock, gain, 76+14*events.noise(), 0.23f, pan);
                start(Effect::Crunch, gain*0.85f, 175, 0.13f+0.26f*s.impact, pan, 0.009f);
                if (s.impact > 0.42f)
                    start(Effect::Chime, s.impact*0.09f, 1450, 0.27f, -pan, 0.072f);
                collisionWait = 0.14f;
            }
            if (!scene.paused && s.car < 0 && scene.car < 0 && s.speed > 0.25f &&
                s.leftFoot != scene.leftFoot) {
                const float pan = s.leftFoot ? -0.17f : 0.17f;
                const float gain = 0.057f+0.064f*unitRange(s.speed/6.4f);
                const float frequency = (s.hardGround ? 134 : 95)+12*events.noise();
                start(Effect::Step, gain, frequency, 0.096f, pan);
                start(Effect::Scuff, gain*(0.58f+0.91f*s.wet), 0, 0.13f, pan, 0.028f);
                if (s.wet > 0.22f)
                    start(Effect::Drop, gain*s.wet*0.73f, 1180, 0.057f, pan, 0.012f);
            }
        }
        engine.set(s, scene);
        scene = s;
    }

    void cue(Cue which) {
        auto ui = [this](Effect shape, float gain, float pitch, float length, float delay = 0) {
            start(shape, gain, pitch, length, 0, delay, true);
        };
        switch (which) {
        case Cue::Click:
            ui(Effect::Tap, 0.104f, 1160, 0.038f);
            break;
        case Cue::Back:
            ui(Effect::Tap, 0.12f, 585, 0.061f);
            break;
        case Cue::Notify:
            ui(Effect::Chime, 0.14f, 1015, 0.26f);
            break;
        case Cue::Success:
            ui(Effect::Tap, 0.087f, 520, 0.052f);
            ui(Effect::Chime, 0.17f, 932, 0.43f, 0.021f);
            ui(Effect::Chime, 0.118f, 1395, 0.58f, 0.115f);
            break;
        case Cue::Failure:
            ui(Effect::Buzz, 0.127f, 230, 0.32f);
            break;
        case Cue::Cash:
            ui(Effect::Chime, 0.104f, 1767, 0.25f);
            ui(Effect::Chime, 0.123f, 2140, 0.33f, 0.053f);
            ui(Effect::Tap, 0.092f, 615, 0.042f, 0.108f);
            break;
        case Cue::Repair:
            ui(Effect::Tool, 0.092f, 440, 0.28f);
            ui(Effect::Knock, 0.107f, 205, 0.112f, 0.24f);
            break;
        case Cue::Message:
            ui(Effect::Tap, 0.107f, 845, 0.089f);
            ui(Effect::Tap, 0.093f, 975, 0.093f, 0.086f);
            break;
        case Cue::Shutter:
            ui(Effect::Tap, 0.12f, 765, 0.023f);
            ui(Effect::Curtain, 0.16f, 1900, 0.047f, 0.004f);
            ui(Effect::Curtain, 0.12f, 1320, 0.039f, 0.065f);
            ui(Effect::Knock, 0.15f, 272, 0.073f, 0.074f);
            break;
        case Cue::DoorOpen:
            // Latch releases, hinge moves, then the door meets its check strap.
            start(Effect::Tap, 0.15f, 708, 0.038f, -0.32f, 0, true);
            start(Effect::Knock, 0.14f, 164, 0.094f, -0.32f, 0.023f, true);
            start(Effect::Hinge, 0.063f, 315, 0.14f, -0.42f, 0.039f, true);
            start(Effect::Knock, 0.093f, 98, 0.15f, -0.46f, 0.162f, true);
            start(Effect::Starter, 0.094f, 106, 0.33f, 0, 0.14f);
            break;
        case Cue::DoorClose:
            // The door sweeps past the listener before the latch catches.
            start(Effect::Scuff, 0.13f, 0, 0.099f, 0.45f, 0, true);
            start(Effect::Knock, 0.28f, 77, 0.24f, 0.31f, 0.061f, true);
            start(Effect::Tap, 0.11f, 854, 0.046f, 0.31f, 0.071f, true);
            break;
        case Cue::Discover:
            // A stamp lands on the journal, with a short metallic ring.
            ui(Effect::Scuff, 0.137f, 0, 0.144f);
            ui(Effect::Knock, 0.134f, 183, 0.105f, 0.042f);
            ui(Effect::Chime, 0.126f, 1488, 0.52f, 0.056f);
            break;
        }
    }

    Stereo sample(float volume) {
        Stereo ui{}, city{};
        const float fade = world(scene.paused ? 0.0f : 1.0f, 0.00095f);
        const float level = fade > 0.00001f ? fade : 0;
        if (!scene.paused) environment();
        if (level > 0) {
            city = atmosphere.sample(scene, noise);
            for (std::size_t i = 0; i < passers.size(); ++i)
                passers[i].sample(scene.traffic[i], atmosphere.wet.y, noise, city);
            engine.sample(scene, atmosphere.wet.y, noise, city);
        }
        for (auto& voice : voices) {
            if (voice.age < voice.duration) voice.sample(voice.ui ? ui : city, noise);
        }
        const float left = city.left + west.sample(city.right);
        const float right = city.right + east.sample(city.left);
        const float gain = master(volume, 0.003f);
        if (gain < 0.00001f) return {};
        return {limit((ui.left+level*left)*gain), limit((ui.right+level*right)*gain)};
    }
};

Mixer::Mixer() : state_(std::make_unique<State>()) {}
Mixer::~Mixer() = default;
void Mixer::setScene(const Scene& scene) { state_->move(scene); }
void Mixer::play(Cue cue) { state_->cue(cue); }

void Mixer::render(float* stereo, unsigned int count, float volume) {
    volume = unitRange(volume);
    for (unsigned int i = 0; i < count; ++i) {
        const Stereo out = state_->sample(volume);
        *stereo++ = out.left;
        *stereo++ = out.right;
    }
}

} // namespace safira::sound
