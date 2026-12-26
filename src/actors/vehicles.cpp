#include "shapes.hpp"
#include "safira/drive.hpp"

namespace safira::actors {
namespace {

constexpr Color glass = paint(0x234362);
constexpr Color rubber = paint(0x1b1927);
constexpr Color steel = paint(0x596174);
constexpr Color chrome = paint(0xb9cacf);
constexpr Color ivory = paint(0xf6dfb0);
constexpr Color gold = paint(0xffba3a);
constexpr Color enamel = paint(0x056e78);

// The cabin extends from back to front along X. Sloped windscreens take
// up rakeFront and rakeBack metres at each end of the cabin.
struct Profile {
    float belt, roof, front, back, rakeFront, rakeBack, wheel, axle;
};
constexpr std::array<Profile, static_cast<int>(Model::Count)> profiles{{
    {0.97f, 1.56f, 1.07f, -1.73f, 0.62f, 0.33f, 0.33f, 1.30f}, // Compact
    {0.98f, 1.54f, 1.10f, -1.52f, 0.58f, 0.55f, 0.34f, 1.49f}, // Taxi
    {1.15f, 2.23f, 1.89f, -2.48f, 0.54f, 0.06f, 0.39f, 1.71f}, // Van
    {1.09f, 1.82f, 1.27f, -0.70f, 0.50f, 0.16f, 0.41f, 1.68f}, // Pickup
    {0.81f, 1.29f, 0.84f, -1.64f, 0.71f, 0.76f, 0.35f, 1.49f}, // Coupe
    {1.00f, 1.66f, 1.14f, -2.17f, 0.57f, 0.27f, 0.35f, 1.53f}  // Wagon
}};

Color lacquer(const Car& car) {
    constexpr Color paints[] = {
        paint(0x098f91), paint(0xcb5140), paint(0x5a8b61), paint(0xd9783f),
        paint(0xe0cfab), paint(0x406698), paint(0x82497a), paint(0x6baaa8)
    };
    const auto index = static_cast<unsigned>(car.paint) % 8;
    if (car.model == Model::Taxi) return gold;
    if (car.model == Model::Van) return mix(paints[index], ivory, 0.53f);
    return mix(paints[index], steel, 0.23f*car.damage);
}

// The emblem lies in the local XZ plane with its fold pointing down the
// length of the car. The same stamp is used on both doors of a parcel van.
void envelope(const Frame& f) {
    bevelBox(f, {}, {0.76f, 0.056f, 1.04f}, enamel, 0.16f);
    block(f, {0, 0.041f, 0}, {0.49f, 0.028f, 0.76f}, gold);
    color(paint(0xae5c25));
    triangle(f.at({0.25f, 0.076f, -0.39f}), f.at({-0.129f, 0.076f, 0}),
             f.at({0.25f, 0.076f, 0.39f}));
    color(paint(0xffdc72));
    triangle(f.at({0.25f, 0.088f, -0.37f}), f.at({-0.047f, 0.088f, 0}),
             f.at({0.25f, 0.088f, 0.37f}));
}

void wheels(const Frame& ground, const Car& car, const Profile& p, float halfWidth, int grip) {
    for (float axle : {-1.0f, 1.0f}) {
        for (float side : {-1.0f, 1.0f}) {
            const float steer = axle > 0 ? car.steer*0.52f : 0;
            const float z = side*(halfWidth - 0.095f);
            // Y of the wheel frame points out of its hub, along the axle.
            const Frame wheel = ground.moved({axle*p.axle, p.wheel, z})
                                      .turn(steer).lean(side*pi*0.5f);
            const float width = 0.132f + 0.009f*static_cast<float>(grip);
            const Ring tread = ring(wheel, {0, width, 0}, p.wheel, p.wheel);
            const Ring innerWall = ring(wheel, {0, -width, 0}, p.wheel, p.wheel);
            band(innerWall, tread, rubber, true);
            underside(innerWall, rubber);
            const Frame hub = wheel.moved({0, width + 0.014f, 0}).turn(car.wheel*side);
            const Color metal = grip ? gold : chrome;
            const float rim = p.wheel*0.63f;
            cap(ring(hub, {}, rim, rim), metal);
            cap(ring(hub, {0, 0.014f, 0}, rim*0.77f, rim*0.77f), steel);
            for (float yaw : {0.0f, pi*0.5f}) {
                block(hub.turn(yaw), {0, 0.024f, 0}, {rim*1.70f, 0.03f, 0.055f}, metal);
            }
        }
    }
}

void lights(const Frame& body, const View& view, const Car& car,
            const Profile& p, float x, float z, int armor) {
    const bool lit = !car.parked && view.night*1.5f + view.wet*0.5f > 0.16f;
    const bool reversing = dot(car.vel, direction(car.yaw)) < -0.25f;
    const Color front = lit ? paint(0xfff7c5) : paint(0xcddad6);
    const Color rear = car.braking ? paint(0xff4631) : lit ? paint(0xff342a) : paint(0xab2636);
    const float h = p.belt - 0.25f;
    const float bump = 0.355f + 0.46f*(p.belt - 0.81f);
    for (float end : {-1.0f, 1.0f}) {
        const Frame f = body.moved({x*end, 0, 0}).turn(end > 0 ? 0 : pi);
        bevelBox(f, {-0.042f, bump, 0}, {0.17f, 0.155f, z*1.78f}, armor ? rubber : steel, 0.18f);
        block(f, {0.05f, bump + 0.034f, 0}, {0.042f, 0.044f, z*1.47f}, chrome);
        if (end > 0) {
            block(f, {-0.018f, h, 0}, {0.091f, 0.178f, z*0.75f}, rubber);
            block(f, {0.034f, h, 0}, {0.031f, 0.037f, z*0.70f}, chrome);
        } else {
            block(f, {0, h, 0}, {0.078f, 0.154f, 0.415f}, ivory);
            block(f, {0.045f, h, -0.145f}, {0.024f, 0.112f, 0.066f}, enamel);
        }
        for (float side : {-1.0f, 1.0f}) {
            const Frame lens = f.moved({-0.014f, h, z*0.61f*side});
            block(lens, {}, {0.116f, 0.196f, z*0.40f}, rubber);
            block(lens, {0.065f, 0.012f, 0}, {0.046f, 0.145f, z*0.329f},
                  end > 0 ? front : rear, false);
            block(lens, {0.068f, 0.01f, 0.167f*side*z}, {0.048f, 0.132f, 0.065f},
                  end < 0 && reversing ? ivory : paint(0xf99128), false);
            if (armor) {
                block(f, {0.085f, bump + 0.066f, side*0.385f*z},
                      {0.111f, 0.232f + 0.041f*static_cast<float>(armor), 0.111f}, rubber);
            }
        }
    }
}

// Inset glass with a band of reflected sky and a narrow glint at the top.
void window(const Ring& lower, const Ring& upper, int i, float start, float end, bool windscreen) {
    const V a = lower[i], b = upper[i], c = upper[i + 1], d = lower[i + 1];
    patch(a, b, c, d, start, end, 0.025f, 0.98f, glass, 0.013f);
    patch(a, b, c, d, start, end, 0.65f, 0.98f,
          windscreen ? paint(0x6095a9) : paint(0x476480), 0.028f);
    patch(a, b, c, d, start, end, 0.90f, 0.98f, paint(0x91bcc2), 0.039f);
}

void cabin(const Frame& body, const Profile& p, const Car& car, Color coat, float z) {
    const Model model = car.model;
    const bool van = model == Model::Van;
    const float topWidth = z*(van ? 0.875f : 0.797f);
    const float start = (p.front + p.back)*0.5f, span = (p.front - p.back)*0.5f;
    const float finish = start + (p.rakeBack - p.rakeFront)*0.5f;
    const float roofSpan = span - (p.rakeFront + p.rakeBack)*0.5f;
    const float top = p.roof - 0.10f;
    const Ring base = ring(body, {start, p.belt, 0}, span, z*0.918f, 0.096f);
    const Ring lip = ring(body, {finish, top, 0}, roofSpan, topWidth, 0.096f);
    band(base, lip, coat);
    window(base, lip, 0, 0.017f, 0.983f, true);
    if (van) {
        window(base, lip, 4, 0.042f, 0.474f, false);
        window(base, lip, 4, 0.526f, 0.958f, false);
    } else {
        window(base, lip, 4, 0.04f, 0.96f, false);
    }
    // A high-mounted stop lamp also reads in the overhead driving view.
    patch(base[4], lip[4], lip[5], base[5], 0.35f, 0.65f, 0.835f, 0.969f,
          car.braking ? paint(0xff5842) : paint(0x84273b), 0.053f);
    for (int side : {2, 6}) {
        // Move from the windscreen toward the rear on both sides.
        const auto pane = [&](float a, float b) {
            window(base, lip, side, side == 2 ? a : 1 - b, side == 2 ? b : 1 - a, false);
        };
        if (van) {
            pane(0.015f, 0.30f);
            const float sign = side == 2 ? 1.0f : -1.0f;
            envelope(body.moved({-0.91f, p.belt + 0.47f, z*0.91f*sign})
                         .lean(sign*(pi*0.50f - 0.05f)).turn(-sign*pi*0.50f));
        } else if (model == Model::Pickup || model == Model::Coupe) {
            pane(0.025f, 0.96f);
        } else if (model == Model::Wagon) {
            pane(0.015f, 0.391f);
            pane(0.422f, 0.736f);
            pane(0.772f, 0.98f);
        } else {
            pane(0.025f, 0.532f);
            pane(0.572f, 0.975f);
        }
    }
    const Color roof = model == Model::Compact ? ivory : model == Model::Coupe ? steel : coat;
    band(lip, ring(body, {finish, p.roof, 0}, roofSpan*0.96f, topWidth*0.94f, 0.151f), roof, true);
}

void accessories(const Frame& body, const Profile& p, Model model, Color coat, bool occupied) {
    const float center = (p.front - p.rakeFront + p.back + p.rakeBack)*0.5f;
    const Frame roof = body.moved({center, p.roof, 0});
    switch (model) {
        case Model::Taxi: {
            const Frame sign = roof.moved({-0.31f, 0.035f, 0});
            bevelBox(sign, {}, {0.402f, 0.081f, 0.88f}, rubber, 0.24f);
            band(ring(sign, {0, 0.035f, 0}, 0.173f, 0.397f, 0.16f),
                 ring(sign, {0, 0.209f, 0}, 0.122f, 0.315f, 0.17f), ivory, true);
            for (int i = -2; i <= 2; ++i) {
                block(sign, {i % 2 ? 0.05f : -0.05f, 0.221f, 0.105f*static_cast<float>(i)},
                      {0.102f, 0.021f, 0.105f}, rubber);
            }
            break;
        }
        case Model::Van:
            for (float side : {-1.0f, 1.0f}) {
                for (float offset : {0.59f, 0.75f}) {
                    bevelBox(roof, {0.02f, 0.014f, side*offset}, {3.08f, 0.055f, 0.071f},
                             mix(coat, ivory, 0.24f), 0.06f);
                }
                block(roof, {side*1.24f, 0.029f, 0}, {0.074f, 0.067f, 1.51f}, steel);
            }
            break;
        case Model::Pickup: {
            const Frame bed = body.moved({-1.565f, p.belt, 0});
            bevelBox(bed, {0, 0.029f, 0}, {1.703f, 0.062f, 1.81f}, rubber, 0.108f);
            for (int i = -3; i <= 3; ++i) {
                block(bed, {0, 0.065f, 0.188f*static_cast<float>(i)}, {1.48f, 0.034f, 0.053f}, steel);
            }
            for (float side : {-1.0f, 1.0f}) {
                block(bed, {0, 0.115f, 0.854f*side}, {1.72f, 0.23f, 0.136f}, coat);
                block(bed, {0, 0.232f, 0.854f*side}, {1.74f, 0.04f, 0.148f}, steel);
            }
            block(bed, {-0.837f, 0.117f, 0}, {0.122f, 0.226f, 1.61f}, coat);
            // A parcel against the front rail leaves most of the ribbed bed visible.
            const Frame parcel = bed.moved({0.364f, 0.273f, -0.253f}).turn(-0.108f);
            block(parcel, {}, {0.601f, 0.391f, 0.658f}, paint(0xc78446));
            block(parcel, {0, 0.197f, 0}, {0.602f, 0.041f, 0.12f}, ivory);
            block(parcel, {0, 0.202f, 0}, {0.071f, 0.051f, 0.665f}, enamel);
            break;
        }
        case Model::Coupe:
            for (float side : {-1.0f, 1.0f}) {
                block(body, {-1.906f, p.belt + 0.081f, 0.509f*side}, {0.124f, 0.169f, 0.067f}, rubber);
            }
            bevelBox(body, {-1.925f, p.belt + 0.183f, 0}, {0.239f, 0.078f, 1.682f}, steel, 0.15f);
            break;
        case Model::Wagon:
            for (float side : {-1.0f, 1.0f}) {
                block(roof, {0, 0.055f, 0.562f*side}, {2.013f, 0.106f, 0.076f}, rubber);
                block(roof, {0.826f*side, 0.101f, 0}, {0.096f, 0.067f, 1.263f}, chrome);
            }
            bevelBox(roof, {-0.245f, 0.153f, 0}, {0.88f, 0.326f, 0.901f}, paint(0x98533c), 0.15f);
            for (float side : {-1.0f, 1.0f}) {
                block(roof, {-0.245f, 0.162f, side*0.259f}, {0.907f, 0.348f, 0.066f}, ivory);
            }
            if (occupied) envelope(roof.moved({-0.245f, 0.364f, 0}).scaled(0.724f));
            break;
        case Model::Compact:
            bevelBox(roof, {0.087f, 0.012f, 0}, {0.793f, 0.044f, 1.07f}, glass, 0.197f);
            break;
        default: break;
    }
    // Reserve the overhead emblem for the player's car. Traffic vans carry
    // the same mark on their side panels only, even in a crowded intersection.
    if (occupied && model != Model::Wagon) {
        const bool taxi = model == Model::Taxi;
        const float height = model == Model::Compact ? 0.065f : 0.028f;
        envelope(roof.moved({taxi ? 0.277f : 0, height, 0}).scaled(taxi ? 0.57f : 1.0f));
    }
}

void panels(const Frame& body, const Profile& p, const Car& car, float x, float z,
            Color coat, int engine) {
    const float y = p.belt;
    const Ring base = ring(body, {0, 0.213f, 0}, x*0.931f, z*0.90f, 0.104f);
    const Ring sill = ring(body, {0, 0.344f, 0}, x*0.98f, z*0.978f, 0.109f);
    const Ring shoulder = ring(body, {0, y - 0.115f, 0}, x, z, 0.114f);
    band(base, sill, rubber);
    band(sill, shoulder, coat);
    band(shoulder, ring(body, {0, y, 0}, x*0.954f, z*0.937f, 0.082f),
         mix(coat, ivory, 0.085f), true);

    for (float side : {-1.0f, 1.0f}) {
        const float mirror = p.front - 0.291f;
        block(body, {mirror, y + 0.047f, z*side}, {0.124f, 0.057f, 0.254f}, rubber);
        bevelBox(body, {mirror, y + 0.112f, (z + 0.123f)*side},
                 {0.163f, 0.141f, 0.234f}, coat, 0.30f);
        block(body, {mirror - 0.079f, y + 0.117f, (z + 0.123f)*side},
              {0.033f, 0.093f, 0.163f}, chrome);
        const Frame panel = body.moved({0, y - 0.211f, z*side});
        if (car.model == Model::Taxi) {
            for (int i = -5; i <= 5; ++i) {
                block(panel, {0.169f*static_cast<float>(i), 0, 0},
                      {0.17f, 0.134f, 0.027f}, i % 2 ? rubber : ivory);
            }
        } else {
            block(panel, {p.front - 0.96f, 0, 0}, {0.223f, 0.053f, 0.044f}, chrome);
            const Color trim = car.model == Model::Wagon ? paint(0x9a5334) : steel;
            block(panel, {0, -0.156f, 0}, {p.axle*1.32f, 0.068f, 0.035f}, trim);
        }
        if (car.damage > 0.23f) {
            const Frame scratch = panel.moved({-0.339f, -0.056f, side*0.032f}).pitch(-0.19f);
            block(scratch, {}, {0.676f*car.damage, 0.067f, 0.015f}, steel);
            block(scratch, {-0.122f, -0.073f, 0}, {0.43f*car.damage, 0.031f, 0.014f}, rubber);
        }
    }
    const float bonnetLength = x*0.917f - p.front;
    const Frame bonnet = body.moved({p.front + bonnetLength*0.5f, p.belt + 0.013f, 0});
    if (engine || car.model == Model::Coupe) {
        for (float side : {-1.0f, 1.0f}) {
            const float width = 0.083f + 0.032f*static_cast<float>(engine);
            block(bonnet, {0, 0, side*0.16f}, {bonnetLength, 0.03f, width}, engine ? gold : ivory);
        }
    }
    if (car.damage > 0.10f) {
        const Frame scrape = bonnet.moved({bonnetLength*0.237f, 0.028f, -0.478f}).turn(0.291f);
        bevelBox(scrape, {}, {0.44f*car.damage, 0.026f, 0.247f}, steel);
        if (car.damage > 0.55f) {
            bevelBox(scrape, {-0.128f, 0.016f, 0.085f}, {0.193f, 0.036f, 0.217f}, rubber);
        }
    }
}

} // namespace

void vehicle(const View& view, const Car& car, const Player* driver) {
    const CarSpec& spec = carSpec(car.model);
    const Profile& p = profiles[static_cast<int>(car.model)];
    const Color coat = lacquer(car);
    const float x = spec.length*0.5f, z = spec.width*0.5f;
    const Frame wheelsOnRoad = pose(car.pos, car.yaw, 0.028f);
    const float dive = car.braking ? -0.031f*std::min(1.0f, length(car.vel)*0.18f) : 0;
    const Frame body = wheelsOnRoad.moved({0, 0.44f, 0})
                                   .lean(car.roll).pitch(dive).moved({0, -0.44f, 0});
    wheels(wheelsOnRoad, car, p, z, driver ? driver->grip : 0);
    panels(body, p, car, x, z, coat, driver ? driver->engine : 0);
    lights(body, view, car, p, x, z, driver ? driver->armor : 0);
    cabin(body, p, car, coat, z);
    accessories(body, p, car.model, coat, driver != nullptr);
}

} // namespace safira::actors
