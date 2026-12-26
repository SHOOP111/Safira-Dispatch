#include "shapes.hpp"

namespace safira::actors {
namespace {

constexpr Color leather = paint(0x7b4129);
constexpr Color ink = paint(0x36283b);
constexpr Color brass = paint(0xffc044);
constexpr Color ivory = paint(0xffebc8);

enum class Style { Shawl, Cap, Robe, Curls, Wrap, Jacket, SunHat, Pack };
struct Outfit {
    Style style;
    Color skin, hair, top, trim, pants;
    float scale;
};

Outfit outfit(unsigned style, bool courier) {
    if (courier) return {Style::Shawl, paint(0xbd744d), ink, paint(0x086775),
                         paint(0x0baea9), paint(0x263459), 1.04f};
    constexpr Color skin[] = {paint(0x8e503d), paint(0xe5a578), paint(0xb46c44),
                              paint(0x734235), paint(0xf1b58b), paint(0xcd8152)};
    constexpr Color fabric[] = {
        paint(0xba5449), paint(0x3e6581), paint(0xf1d6ac), paint(0x457d7d),
        paint(0xf09f3f), paint(0x975872), paint(0x51746a), paint(0xffcc76),
        paint(0x815e92), paint(0x37788f), paint(0xe37959), paint(0x798aba)
    };
    constexpr Color hair[] = {ink, paint(0x60352d), paint(0x281f29), paint(0xc8bca8)};
    constexpr Color pants[] = {paint(0x293751), paint(0x56424b), paint(0x495665), paint(0xa87c5f)};
    const unsigned top = (style >> 3) % 12;
    return {static_cast<Style>(style % 8), skin[(style >> 7) % 6], hair[(style >> 12) % 4],
            fabric[top], fabric[(top + 2 + (style >> 10) % 8) % 12], pants[(style >> 8) % 4],
            0.84f + 0.023f*static_cast<float>((style >> 13) % 8)};
}

// The width of the ribbon is perpendicular to both the seam and its facing.
void ribbon(const Frame& f, V from, V to, V facing, float width, Color col) {
    const V half = normalized(cross(facing, to - from))*(width*0.5f);
    face(f.at(from - half), f.at(to - half), f.at(to + half), f.at(from + half), col);
}

void satchel(const Frame& torso, float swing, float lift) {
    ribbon(torso, {0.165f, 0.55f, -0.196f}, {0.178f, 0.10f, 0.217f}, {1, 0, 0}, 0.074f, leather);
    ribbon(torso, {-0.174f, 0.55f, -0.196f}, {-0.19f, 0.18f, 0.153f}, {-1, 0, 0}, 0.08f, leather);
    const Frame bag = torso.moved({-0.235f - 0.04f*lift, 0.14f + 0.04f*lift, 0.19f})
                            .turn(-0.45f).lean(0.11f + 0.16f*swing);
    bevelBox(bag, {}, {0.23f, 0.31f, 0.415f}, paint(0xd38328), 0.16f);
    bevelBox(bag, {0, 0.088f, 0}, {0.266f, 0.156f, 0.437f}, brass, 0.14f);
    block(bag, {-0.137f, 0.016f, 0}, {0.034f, 0.112f, 0.085f}, leather);
    block(bag, {-0.159f, 0.013f, 0}, {0.014f, 0.048f, 0.064f}, ivory);
    for (float side : {-1.0f, 1.0f}) {
        block(bag, {-0.015f, 0.17f, side*0.135f}, {0.20f, 0.014f, 0.021f}, leather);
    }
}

void scarf(const Frame& head, Color cloth, bool courier, float motion, float flutter) {
    const Color fold = mix(cloth, ink, 0.26f);
    const Color edge = mix(cloth, ivory, 0.19f);
    const Ring cape = ring(head, {-0.032f, -0.136f, 0}, 0.235f, 0.315f);
    const Ring chin = ring(head, {0, 0.067f, 0}, 0.255f, 0.27f);
    const Ring cheeks = ring(head, {-0.048f, 0.15f, 0}, 0.252f, 0.262f);
    const Ring brow = ring(head, {-0.022f, 0.32f, 0}, 0.285f, 0.267f);
    const Ring crown = ring(head, {-0.045f, 0.45f, 0}, 0.193f, 0.19f);
    band(cape, chin, fold);
    band(chin, cheeks, edge);
    band(cheeks, brow, cloth);
    band(brow, crown, cloth);
    band(crown, ring(head, {-0.055f, 0.485f, 0}, 0.104f, 0.102f), edge, true);
    if (!courier) return;

    // A pin at the left temple and a loose, gold-edged fold over the back.
    const Frame pin = head.moved({0.059f, 0.203f, -0.267f}).pitch(0.785f);
    block(pin, {}, {0.092f, 0.092f, 0.031f}, brass);
    block(pin, {0, 0, -0.02f}, {0.045f, 0.045f, 0.015f}, ivory);
    const V tail{-0.306f - 0.31f*motion, -0.34f + 0.17f*motion + 0.035f*flutter,
                 0.095f + 0.068f*flutter};
    const Ring start = ring(head, {-0.218f, 0.14f, 0.067f}, 0.094f, 0.135f, 0.26f);
    const Ring mid = ring(head, {-0.28f - motion*0.09f, -0.05f, 0.079f}, 0.047f, 0.14f, 0.22f);
    const Ring end = ring(head, tail, 0.03f, 0.118f, 0.20f);
    band(mid, start, cloth, true);
    band(end, mid, edge);
    band(ring(head, tail + V{-0.032f*motion, -0.039f, 0}, 0.028f, 0.12f, 0.15f), end, brass);
}

void headwear(const Frame& h, const Outfit& o) {
    const Ring hairline = ring(h, {-0.025f, 0.314f, 0}, 0.263f, 0.247f);
    band(ring(h, {-0.135f, 0.132f, 0}, 0.118f, 0.214f), hairline, o.hair);
    band(hairline, ring(h, {-0.02f, 0.42f, 0}, 0.17f, 0.174f), o.hair, true);
    switch (o.style) {
        case Style::Robe:
            bevelBox(h, {-0.02f, 0.392f, 0}, {0.46f, 0.112f, 0.46f}, ivory, 0.57f);
            bevelBox(h, {-0.02f, 0.351f, 0}, {0.468f, 0.03f, 0.468f}, o.trim, 0.57f);
            break;
        case Style::SunHat:
            bevelBox(h, {0, 0.343f, 0}, {0.79f, 0.046f, 0.78f}, paint(0xf7ce85), 0.58f);
            bevelBox(h, {0, 0.393f, 0}, {0.49f, 0.07f, 0.49f}, leather, 0.58f);
            bevelBox(h, {0, 0.449f, 0}, {0.47f, 0.09f, 0.47f}, paint(0xe8b568), 0.58f);
            break;
        case Style::Curls:
            bevelBox(h, {-0.203f, 0.419f, 0}, {0.283f, 0.205f, 0.29f}, o.hair, 0.58f);
            bevelBox(h, {-0.157f, 0.38f, 0}, {0.291f, 0.053f, 0.306f}, o.trim);
            break;
        case Style::Cap:
            bevelBox(h, {0.241f, 0.317f, 0}, {0.275f, 0.044f, 0.467f}, o.trim);
            band(ring(h, {0, 0.31f, 0}, 0.26f, 0.264f),
                 ring(h, {-0.015f, 0.45f, 0}, 0.22f, 0.215f), o.trim, true);
            break;
        default: break;
    }
}

void portrait(const Frame& h, const Outfit& o, bool courier, float motion, float flutter) {
    const Ring jaw = ring(h, {0.06f, 0.021f, 0}, 0.146f, 0.123f);
    const Ring cheeks = ring(h, {0.033f, 0.116f, 0}, 0.215f, 0.213f);
    const Ring brow = ring(h, {0.025f, 0.30f, 0}, 0.221f, 0.22f);
    band(jaw, cheeks, o.skin);
    band(cheeks, brow, o.skin, true);
    if (o.style == Style::Shawl || o.style == Style::Wrap) {
        scarf(h, o.trim, courier, motion, flutter);
    } else {
        bevelBox(h, {0, 0.016f, 0}, {0.226f, 0.21f, 0.24f}, o.skin);
        headwear(h, o);
    }
    for (float side : {-1.0f, 1.0f}) {
        block(h, {0.249f, 0.204f, 0.079f*side}, {0.022f, 0.048f, 0.037f}, ink);
        if (courier) block(h, {0.248f, 0.257f, 0.078f*side}, {0.016f, 0.015f, 0.067f}, ink);
    }
    block(h, {0.253f, 0.158f, 0}, {0.045f, 0.049f, 0.036f}, o.skin);
    block(h, {0.247f, 0.105f, 0}, {0.016f, 0.014f, 0.076f}, paint(0x813939));
}

void leg(const Frame& f, Color pants, float side, float hips, float step, float lift, bool courier) {
    const V hip{0, hips, side*0.119f};
    const V ankle{step, 0.11f + lift, side*0.119f};
    const V axis = ankle - hip;
    // Solve the knee on the forward side of the two-segment leg. During
    // stance the heel stays on the road while the torso moves over it.
    const V knee = (hip + ankle)*0.5f + normalized({-axis.y, axis.x, 0})*
                   std::sqrt(std::max(0.0009f, 0.36f*0.36f - inner(axis, axis)*0.25f));
    const Ring hinge = ring(f, knee, 0.106f, 0.095f, 0.38f);
    band(hinge, ring(f, hip, 0.126f, 0.116f, 0.38f), pants);
    band(ring(f, ankle, 0.087f, 0.081f, 0.36f), hinge, pants);
    const Frame boot = f.moved(ankle).pitch(-lift*1.05f);
    const Color shoe = courier ? leather : ink;
    bevelBox(boot, {0.056f, -0.051f, 0}, {0.333f, 0.116f, 0.181f}, shoe, 0.29f);
    if (courier) {
        bevelBox(boot, {0.056f, -0.101f, 0}, {0.342f, 0.031f, 0.19f}, ink, 0.29f);
        band(ring(f, ankle - V{0, 0.04f, 0}, 0.096f, 0.094f),
             ring(f, ankle + (knee - ankle)*0.44f, 0.117f, 0.114f), shoe, true);
    }
}

void arm(const Frame& body, const Outfit& o, float side, float swing, float run, bool courier) {
    const Frame upper = body.moved({0, 0.525f, 0.248f*side})
                            .pitch(-0.15f - swing*0.65f - 0.26f*run).lean(-0.145f*side);
    const Frame lower = upper.moved({0, -0.261f, 0}).pitch(0.31f + 0.77f*run);
    band(ring(upper, {0, -0.308f, 0}, 0.087f, 0.086f),
         ring(upper, {0, 0.049f, 0}, 0.115f, 0.109f), o.top, true);
    bevelBox(lower, {0, -0.102f, 0}, {0.155f, 0.274f, 0.162f}, o.top);
    bevelBox(lower, {0, -0.226f, 0}, {0.165f, 0.061f, 0.17f}, courier ? ivory : o.trim);
    bevelBox(lower, {0, -0.291f, 0}, {0.149f, 0.104f, 0.139f}, o.skin);
}

} // namespace

void person(const View& view, Vec pos, Vec vel, float yaw, float stride, unsigned style, bool courier) {
    const Outfit o = outfit(style, courier);
    const float speed = length(vel);
    const float motion = std::min(speed/1.65f, 1.0f);
    const float run = std::clamp((speed - 3.0f)/3.5f, 0.0f, 1.0f);
    const float swing = std::sin(stride)*motion, lift = std::cos(stride)*motion;
    const float time = view.seconds + static_cast<float>(style % 53);
    const float breath = std::sin(time*2.52f);
    const float hips = 0.785f + 0.027f*lift*lift - 0.043f*swing*swing - 0.055f*run;
    const Frame root = pose(pos, yaw, 0.037f).scaled(o.scale);
    const Frame body = root.moved({0, hips + 0.009f*breath, 0.013f*swing})
                           .turn(-0.12f*swing).pitch(-0.035f*motion - 0.174f*run);
    for (float side : {-1.0f, 1.0f}) {
        leg(root, o.pants, side, hips, side*swing*(0.294f + run*0.152f),
            std::max(0.0f, lift*side)*(0.144f + run*0.109f), courier);
        arm(body, o, side, swing*side, run, courier);
    }
    const bool robe = o.style == Style::Robe || o.style == Style::Wrap;
    const float hem = robe ? -0.45f : courier || o.style == Style::Shawl ? -0.208f : -0.015f;
    const float width = robe ? 0.31f + motion*0.162f : 0.212f + 0.104f*motion;
    const Ring waist = ring(body, {0, 0.164f, 0}, 0.163f, 0.219f, 0.36f);
    const Ring skirt = ring(body, {0, hem, 0}, width, 0.276f, 0.38f);
    const Ring shoulders = ring(body, {0, 0.55f, 0}, 0.168f, 0.264f, 0.39f);
    band(ring(body, {0, hem - 0.042f, 0}, width + 0.007f, 0.28f, 0.38f), skirt, courier ? brass : o.trim);
    band(skirt, waist, o.top);
    band(waist, shoulders, o.top);
    band(shoulders, ring(body, {0, 0.614f, 0}, 0.136f, 0.177f), o.top, true);
    if (courier) {
        satchel(body, swing, std::abs(lift));
    } else if (o.style == Style::Pack) {
        bevelBox(body, {-0.222f, 0.321f, 0}, {0.225f, 0.402f, 0.37f}, o.trim);
        bevelBox(body, {-0.32f, 0.226f, 0}, {0.116f, 0.156f, 0.323f}, leather);
    } else if (o.style == Style::Jacket || o.style == Style::Cap) {
        block(body, {0.166f, 0.351f, 0}, {0.026f, 0.424f, 0.161f}, ivory);
    } else if (robe) {
        bevelBox(body, {0, 0.169f, 0}, {0.368f, 0.077f, 0.484f}, o.trim, 0.34f);
    }
    const float glance = 0.125f*(1 - motion)*std::sin(time*1.49f);
    const Frame head = body.moved({0, 0.637f, 0}).turn(0.115f*swing + glance)
                           .pitch(0.097f + run*0.14f + breath*0.027f);
    portrait(head, o, courier, motion, std::sin(time*4.45f + stride)*0.66f + swing*0.47f);
}

} // namespace safira::actors
