#include "safira/portraits.hpp"
#include "safira/base.hpp"
#include <initializer_list>

namespace safira {
namespace {

constexpr Color rgb(unsigned c) {
    return {static_cast<unsigned char>(c >> 16), static_cast<unsigned char>(c >> 8),
            static_cast<unsigned char>(c), 255};
}
constexpr Color ink = rgb(0x071e29), contour = rgb(0x302234), brass = rgb(0xffc65d),
                ivory = rgb(0xffefc8), sea = rgb(0x12636a), mint = rgb(0x76dbbc),
                clay = rgb(0xc4513c), sky = rgb(0x28596e);

Color tint(Color a, Color b, float t) {
    return {static_cast<unsigned char>(a.r + (b.r - a.r)*t),
            static_cast<unsigned char>(a.g + (b.g - a.g)*t),
            static_cast<unsigned char>(a.b + (b.b - a.b)*t), 255};
}

// Each miniature is drawn in a 200-unit square, centered on its frame.
struct Miniature {
    Vec center;
    float scale;
    Vector2 at(Vec v) const { return {center.x + scale*v.x, center.y + scale*v.y}; }
    void dot(Vec v, float radius, Color c) const { DrawCircleV(at(v), scale*radius, c); }
    void ring(Vec v, float radius, float width, Color c) const {
        DrawRing(at(v), (radius - width)*scale, radius*scale, 0, 360, radius > 50 ? 64 : 24, c);
    }
    void oval(Vec v, float w, float h, Color c) const {
        const auto p = at(v);
        DrawEllipse(static_cast<int>(std::round(p.x)), static_cast<int>(std::round(p.y)), w*scale, h*scale, c);
    }
    void line(Vec a, Vec b, float width, Color c) const {
        DrawLineEx(at(a), at(b), width*scale, c);
    }
    void tri(Vec a, Vec b, Vec d, Color c) const {
        if (safira::dot(right(b - a), d - a) > 0) std::swap(b, d);
        DrawTriangle(at(a), at(b), at(d), c);
    }
    void poly(Color c, std::initializer_list<Vec> vertices) const {
        const Vec* v = vertices.begin();
        for (std::size_t i = 2; i < vertices.size(); ++i) tri(v[0], v[i - 1], v[i], c);
    }
    void stroke(Vec a, Vec b, Vec d, float w, Color c) const {
        Vec prev = a;
        for (int i = 1; i <= 8; ++i) {
            const float t = i/8.f;
            const Vec next = a*((1-t)*(1-t)) + b*(2*t*(1-t)) + d*(t*t);
            line(prev, next, w, c);
            prev = next;
        }
    }
    void sparkle(Vec p, float r, Color c) const {
        for (Vec axis : {Vec{r,0}, Vec{0,r}, Vec{-r,0}, Vec{0,-r}}) {
            tri(p + axis, p - right(axis)*.24f, p + right(axis)*.24f, c);
        }
    }
};

enum class Look { Scarf, Waves, Baker, Bun, Curls, Parted, Receding, HardHat, Cap, Captain, Knit };
enum Detail : unsigned {
    Specs = 1, Grey = 2, Beard = 4, Moustache = 8, Freckles = 16, Earrings = 32,
    Child = 64, Stern = 128, Lapels = 256, Pencil = 512, Harness = 1024, Courier = 2048
};
struct Portrait {
    std::string_view name;
    Look look;
    Color skin, hair, clothes, accent, field;
    unsigned detail;
    float width;
};

constexpr Portrait cast[] = {
    {"Layla", Look::Scarf, rgb(0xbd744d), contour, rgb(0x086775), rgb(0x0baea9), rgb(0x743c4b),
        Courier, 36},
    {"Nabil", Look::Waves, rgb(0xb36846), rgb(0x534650), sea, ivory, sky,
        Grey | Moustache | Lapels, 41},
    {"Huda", Look::Scarf, rgb(0xa76248), rgb(0x645254), rgb(0x674561), rgb(0xb96562), sea,
        Grey | Specs, 39},
    {"Mariam", Look::Scarf, rgb(0x844739), contour, rgb(0x2c4c50), rgb(0xe59a3b), sky,
        Specs, 36},
    {"Idris", Look::Baker, rgb(0xd7905b), rgb(0x502e2e), ivory, clay, sea,
        Beard | Moustache | Harness, 42},
    {"Ms. Rana", Look::Bun, rgb(0xf0b581), rgb(0x582f30), rgb(0xa84850), ivory, sky,
        Specs | Lapels | Earrings, 35},
    {"Sami", Look::Curls, rgb(0xb5704e), rgb(0x432332), sea, brass, rgb(0x884859),
        Child | Freckles, 38},
    {"Dalia", Look::Curls, rgb(0xd98c5d), rgb(0x342535), rgb(0x563c65), mint, sea,
        Pencil | Earrings | Lapels, 36},
    {"Yunus", Look::Parted, rgb(0x925337), rgb(0x2e222c), rgb(0x364456), ivory, rgb(0x824554),
        Specs | Lapels, 35},
    {"Salim", Look::Receding, rgb(0xc87852), rgb(0x392d34), rgb(0x405563), rgb(0xbec8ab), sea,
        Beard | Stern | Lapels, 42},
    {"Nora", Look::HardHat, rgb(0x753f31), rgb(0x231e2e), rgb(0x265567), brass, rgb(0x844352),
        Harness | Stern, 36},
    {"Attendant", Look::Cap, rgb(0xd89763), rgb(0x603934), rgb(0x2e7477), ivory, sky,
        Freckles | Lapels, 37},
    {"Amal", Look::Captain, rgb(0xae6343), rgb(0x472735), rgb(0x24324a), ivory, sea,
        Earrings | Lapels, 37},
    {"Watchkeeper", Look::Knit, rgb(0xbe8055), rgb(0x98877a), rgb(0x305377), clay, sea,
        Grey | Beard | Moustache, 40},
    {"Zahra", Look::Scarf, rgb(0xb57350), rgb(0x483a42), rgb(0x3b3e5e), rgb(0x7185bb), sea,
        Freckles, 40},
    {"Farah", Look::Scarf, rgb(0xd28459), rgb(0x523137), sea, rgb(0xa55074), sky,
        Freckles | Specs, 38},
    {"Iman", Look::Bun, rgb(0xd28459), rgb(0x523137), rgb(0xa55074), ivory, sea,
        Freckles | Harness, 38},
    {"Safiya", Look::Scarf, rgb(0x87483c), contour, rgb(0xb85e40), rgb(0xf1cea1), sky,
        0, 34},
    {"Council clerk", Look::Parted, rgb(0xd58b5f), rgb(0x39252b), rgb(0x753b50), ivory, sea,
        Specs | Lapels | Stern, 38}
};

void bust(const Miniature& m, const Portrait& p) {
    const Color under = tint(p.clothes, ink, .40f);
    // The lower silhouette follows the inner rim.
    m.poly(under, {{-65,57},{-57,41},{-24,29},{22,29},{56,42},{65,57},
                   {52,71},{30,82},{0,88},{-30,82},{-52,71}});
    m.poly(p.clothes, {{-65,57},{-55,42},{-21,30},{20,30},{47,44},{37,77},
                       {0,88},{-30,82},{-52,71}});
    if (p.detail & Harness) {
        for (float s : {-1.f, 1.f}) {
            m.line({31*s,36}, {39*s,77}, 12, p.accent);
            m.line({31*s,36}, {39*s,77}, 3, ivory);
        }
    }
    if (p.detail & Courier) {
        m.line({44,39}, {-18,84}, 13, rgb(0x643526));
        m.line({43,40}, {-17,84}, 2, brass);
        m.poly(brass, {{9,56},{17,65},{6,74},{-2,65}});
        m.poly(rgb(0x7b4129), {{9,60},{13,65},{6,70},{2,65}});
    }
    if (p.look != Look::Scarf) {
        m.oval({0,33}, 19, 20, tint(p.skin, contour, .22f));
        if (p.detail & Lapels) {
            m.poly(p.accent, {{-16,42},{0,51},{16,42},{1,79}});
            for (float s : {-1.f, 1.f}) {
                m.poly(under, {{s*20,30},{s*34,48},{s*23,51},{s*2,79}});
            }
        } else {
            m.stroke({-19,43},{-1,65},{19,43}, 5, p.accent);
        }
    }
    if (p.look == Look::Captain) {
        for (float s : {-1.f, 1.f}) {
            m.line({32*s,39}, {52*s,48}, 7, brass);
            m.dot({32*s,39}, 3, ivory);
        }
    }
}

void silhouette(const Miniature& m, const Portrait& p) {
    if (p.look == Look::Scarf) {
        const Color dark = tint(p.accent, ink, .34f);
        m.oval({-3,-11}, 51, 61, p.accent);
        m.poly(dark, {{-51,-11},{43,-14},{52,43},{11,60},{-45,39}});
        m.poly(p.accent, {{-51,-17},{-26,13},{-15,41},{-60,49},{-53,12}});
        m.oval({0,-6}, 45, 53, dark);
        m.stroke({-46,-26},{-35,-78},{12,-61}, 3, tint(p.accent, ivory, .4f));
    } else {
        if (p.look == Look::Bun) {
            m.dot({-22,-58}, 23, p.hair);
            m.line({-39,-55},{-6,-70}, 6, p.accent);
        }
        m.oval({-2,-18}, p.width+6, 49, p.hair);
        if (p.look == Look::Captain || p.look == Look::HardHat || p.look == Look::Curls) {
            for (float s : {-1.f, 1.f}) {
                m.oval({-1+32*s,3}, 19, p.detail & Child ? 16.f : 35.f, p.hair);
            }
        }
        for (float s : {-1.f, 1.f}) {
            m.oval({p.width*s,0}, 8, 12, p.skin);
            m.oval({(p.width+2)*s,0}, 3, 6, tint(p.skin, contour, .25f));
            if (p.detail & Earrings) {
                m.ring({(p.width+3)*s,12}, 6, 3, brass);
            }
        }
    }
}

void features(const Miniature& m, const Portrait& p) {
    const float w = p.width, eyeY = p.detail & Child ? -2.f : -7.f;
    const bool elder = p.detail & Grey, stern = p.detail & Stern;
    const Color shade = tint(p.skin, contour, .25f), light = tint(p.skin, ivory, .17f);
    const Color brow = elder ? tint(p.hair, ivory, .17f) : p.hair;
    m.oval({1,-10}, w, 48, shade);
    m.oval({-3,-11}, w-3, 46, p.skin);
    m.poly(light, {{-w+4,-25},{-w+12,-34},{-w+10,-7},{-w+4,3}});
    if (p.detail & Beard) {
        m.oval({0,16}, w-4, elder ? 30.f : 25.f, p.hair);
        m.oval({-1,4}, w-5, 22, p.skin);
        m.oval({0,20}, 15, 9, p.skin);
    }
    for (float s : {-1.f,1.f}) {
        const float x = s*w*.45f;
        const float y = eyeY + s;
        m.stroke({x-10*s,y-(stern ? 6 : 11)},{x+2*s,y-18},{x+11*s,y-11},
                 elder || stern ? 4.f : 3.3f, brow);
        m.oval({x,y+1}, 8, 4.8f, ivory);
        m.dot({x+1,y+1}, p.detail & Child ? 5.6f : 4.9f, contour);
        m.stroke({x-8,y+1},{x,y-7},{x+9,y}, 2.8f, contour);
        m.dot({x-.5f,y-.5f}, 1.6f, ivory);
        if (elder) m.stroke({x-7,y+8},{x,y+12},{x+8,y+7}, 1.8f, shade);
        if (p.detail & Freckles) {
            m.dot({x+1,y+11}, 1.8f, shade);
            m.dot({x+7*s,y+9}, 1.7f, shade);
            m.dot({x+5*s,y+14}, 1.3f, shade);
        }
    }
    m.poly(shade, {{2,-4},{8,8},{-1,10}});
    m.line({0,2},{0,7}, 2.2f, light);
    const Color lip = tint(contour, clay, .36f);
    m.stroke({-10,17},{0,stern ? 16.f : 23.f},{11,stern ? 19.f : 16.f}, 3.2f, lip);
    if (p.detail & Moustache) {
        for (float s : {-1.f, 1.f}) {
            m.poly(p.hair, {{0,11},{10*s,10},{19*s,18},{4*s,16}});
        }
    }
    if (p.detail & Specs) {
        const Color wire = p.look == Look::Scarf ? rgb(0x522d37) : ink;
        m.line({-5,eyeY},{5,eyeY}, 3, wire);
        for (float s : {-1.f, 1.f}) {
            const Vec center{s*w*.45f, eyeY+1+s};
            m.ring(center, 13.8f, 2.9f, wire);
            m.line(center+Vec{12*s,-3}, {w*s,eyeY-5}, 3, wire);
            m.line(center+Vec{-9,-5}, center+Vec{-5,-9}, 2.1f, ivory);
        }
    }
}

void wrap(const Miniature& m, const Portrait& p) {
    const Color dark = tint(p.accent, ink, .36f);
    const Color edge = tint(p.accent, ivory, .46f);
    m.poly(p.accent, {{-p.width,-31},{-29,-52},{0,-65},{2,-51}});
    m.poly(p.accent, {{2,-51},{0,-65},{28,-53},{p.width,-30}});
    m.stroke({-p.width+1,-24},{-12,-42},{2,-51}, 8, dark);
    m.stroke({2,-51},{22,-41},{p.width,-25}, 8, dark);
    m.stroke({-p.width,-31},{-12,-46},{2,-55}, 10, p.accent);
    m.stroke({1,-55},{23,-47},{p.width+2,-30}, 11, p.accent);
    m.poly(dark, {{-46,4},{-23,29},{22,40},{-8,57},{-50,41}});
    m.poly(p.accent, {{-41,8},{-20,29},{9,40},{-12,47},{-48,34}});
    m.poly(p.accent, {{48,-7},{55,33},{21,51},{-26,66},{-35,49},{16,33}});
    m.stroke({-30,53},{30,39},{47,7}, 4, edge);
    m.stroke({-20,60},{30,45},{47,29}, 2, dark);
    if (p.detail & Grey) {
        for (int i = 0; i < 5; ++i) {
            const float d = static_cast<float>(i);
            m.sparkle({-48 + 6*d,-24 - 8*d}, 4, ivory);
        }
    }
    const Vec pin{40,22};
    m.dot(pin, 8, dark);
    m.dot(pin, 6, brass);
    m.sparkle(pin, 5, ivory);
    if (p.detail & Courier) {
        m.poly(brass, {{36,30},{44,30},{40,41}});
        m.dot(pin, 3, sea);
    }
}

void headwear(const Miniature& m, const Portrait& p) {
    const Color sheen = tint(p.hair, ivory, .22f);
    switch (p.look) {
        case Look::Scarf: wrap(m,p); break;
        case Look::Waves:
            for (int i = -2; i <= 2; ++i) {
                m.dot({i*14.f,-51+i*i*3.f}, 15, p.hair);
            }
            m.stroke({-32,-39},{-19,-65},{11,-49}, 4, sheen);
            m.stroke({-39,-33},{-42,-19},{-37,-10}, 7, rgb(0xb39d93));
            m.stroke({36,-37},{41,-21},{38,-7}, 6, rgb(0xb39d93));
            break;
        case Look::Curls:
            for (int i = -3; i <= 3; ++i) {
                const Vec curl{i*12.f,-52+i*i*2.2f};
                m.dot(curl, i%2 ? 16.f : 13.f, p.hair);
                m.stroke(curl+Vec{-8,0}, curl+Vec{-5,-11}, curl+Vec{6,-6}, 2.7f, sheen);
            }
            if (p.detail & Pencil) {
                m.line({39,-7},{54,-53}, 5, brass);
                m.line({52,-47},{54,-53}, 5, clay);
            }
            break;
        case Look::Bun:
        case Look::Parted:
            m.oval({-10,-51}, 30, 13, p.hair);
            m.poly(p.hair, {{-42,-36},{-32,-53},{18,-56},{-23,-32},{-34,-18}});
            m.poly(p.hair, {{13,-54},{29,-48},{39,-28},{36,-19}});
            m.stroke({-31,-38},{-23,-54},{2,-54}, 3, sheen);
            break;
        case Look::Receding:
            m.oval({0,-47}, 25, 12, p.skin);
            m.stroke({-36,-31},{-34,-43},{-24,-46}, 4, sheen);
            m.stroke({30,-40},{40,-26},{36,-10}, 5, sheen);
            break;
        case Look::Baker:
            m.dot({-24,-50}, 21, ivory);
            m.dot({22,-53}, 21, ivory);
            m.dot({-2,-59}, 23, ivory);
            m.poly(rgb(0xe2c9ab), {{-41,-49},{41,-47},{36,-28},{-36,-29}});
            m.line({-38,-36},{36,-35}, 8, ivory);
            break;
        case Look::Captain:
            m.oval({-1,-55}, 43, 22, ivory);
            m.poly(ink, {{-41,-49},{38,-49},{35,-34},{-38,-32}});
            m.oval({6,-34}, 44, 8, contour);
            m.stroke({-35,-43},{0,-36},{33,-44}, 3, brass);
            m.dot({2,-50}, 9, ink);
            m.sparkle({2,-50}, 7, brass);
            break;
        case Look::Cap:
            m.oval({0,-47}, 42, 26, sea);
            m.oval({8,-32}, 46, 8, ink);
            m.sparkle({5,-50}, 10, p.accent);
            break;
        case Look::Knit:
            m.oval({-2,-49}, 41, 26, p.accent);
            m.line({-44,-39},{42,-37}, 19, tint(p.accent, ink, .24f));
            for (int i = -4; i <= 4; ++i) m.line({9.f*i,-45},{9.f*i,-32}, 2, p.accent);
            break;
        case Look::HardHat:
            m.oval({-2,-45}, 41, 29, brass);
            m.line({-46,-32},{48,-32}, 9, rgb(0xdb7a2a));
            m.line({-46,-36},{48,-36}, 8, brass);
            m.line({0,-74},{0,-38}, 8, rgb(0xf69b2c));
            m.stroke({-33,-46},{-31,-59},{-15,-63}, 4, ivory);
            break;
    }
}

void waves(const Miniature& m) {
    for (int i = 0; i < 3; ++i) {
        const float y = 33 + i*10.f, r = 59 - i*10.f;
        m.stroke({-r,y},{-r*.5f,y+8},{0,y}, 4, i == 1 ? mint : ivory);
        m.stroke({0,y},{r*.5f,y+8},{r,y}, 4, i == 1 ? mint : ivory);
    }
}

// A scene caption can stand in for a speaker, and the investigation prompts
// include notes, logs and other objects. Give these their own small prints.
void vignette(const Miniature& m, std::string_view speaker) {
    if (speaker == "Sabil Fountain" || speaker == "Palm Clinic" ||
        speaker == "Workshop bench" || speaker == "Jasmine Garden") {
        m.oval({-10,0}, 35, 33, rgb(0x327799));
        m.poly(rgb(0x327799), {{-33,-7},{-22,-42},{4,-42},{19,-9}});
        m.line({-29,-40},{10,-40}, 9, ivory);
        m.stroke({-22,-25},{-36,-12},{-33,5}, 5, mint);
        m.stroke({9,-22},{46,-19},{20,5}, 6, brass);
        m.line({-37,14},{16,14}, 4, ivory);
        m.ring({45,7}, 12, 5, brass);
        m.poly(brass, {{13,0},{42,0},{38,27},{17,27}});
        m.line({12,2},{43,2}, 4, ivory);
        waves(m);
    } else if (speaker == "Ferry Terminal" || speaker == "Maritime Museum" ||
               speaker == "Customs Bridge" || speaker == "Sailcloth Warehouse" ||
               speaker == "The Last Boat Home") {
        m.dot({28,-29}, 18, brass);
        m.line({-13,-56},{-13,14}, 4, brass);
        m.tri({-17,-50},{-17,5},{-47,5}, ivory);
        m.tri({-8,-36},{-8,5},{30,5}, mint);
        m.poly(clay, {{-56,10},{55,10},{36,29},{-35,29}});
        m.line({-55,12},{56,12}, 5, ivory);
        waves(m);
    } else if (speaker == "Al-Nur Mosque" || speaker == "Hill Observatory" ||
               speaker == "Council chamber") {
        m.dot({0,-19}, 39, brass);
        m.dot({7,-25}, 37, sky);
        m.sparkle({27,-44}, 12, ivory);
        m.sparkle({-40,-45}, 7, mint);
        m.poly(ink, {{-53,11},{47,11},{47,43},{-53,43}});
        m.oval({0,12}, 33, 30, ink);
        m.line({-45,-19},{-45,38}, 12, ink);
        m.tri({-45,-34},{-56,-17},{-34,-17}, brass);
        for (float x : {-25.f,0.f,25.f}) {
            m.oval({x,24}, 6, 9, ivory);
            m.line({x,23},{x,32}, 12, ivory);
        }
        m.line({-58,44},{53,44}, 4, brass);
    } else if (speaker == "Olive School" || speaker == "Public Library" ||
               speaker == "Shift book" || speaker == "The Open Register") {
        m.line({0,-29},{0,50}, 12, clay);
        for (float s : {-1.f, 1.f}) {
            m.poly(clay, {{0,-25},{59*s,-35},{59*s,37},{0,46}});
            m.poly(ivory, {{0,-23},{28*s,-35},{54*s,-36},{54*s,31},{29*s,32},{0,40}});
            for (float y : {-13.f, 0.f, 13.f}) {
                m.stroke({8*s,y},{29*s,y-8},{44*s,y-7}, 3, sea);
            }
        }
        m.line({0,-22},{0,39}, 3, brass);
        m.poly(clay, {{26,-35},{36,-36},{36,-10},{31,-16},{26,-10}});
    } else if (speaker == "Atlas Stadium") {
        m.dot({0,4}, 49, ivory);
        m.ring({0,4}, 49, 5, brass);
        const Vec middle{0,4};
        for (int i = 0; i < 5; ++i) {
            const Vec d = direction(.4f*pi*i - .5f*pi);
            const Vec a = middle + d*20, b = middle + d*35;
            m.tri(middle, a, middle + direction(.4f*pi*(i+1) - .5f*pi)*20, ink);
            m.line(a,b,3,ink);
            m.poly(ink,{b,b+right(d)*13+d*6,b+d*10,b-right(d)*13+d*6});
        }
    } else if (speaker == "Keepers of the Keys" || speaker == "Silk Souk") {
        m.stroke({-32,-19},{-51,-64},{24,-58}, 6, mint);
        m.stroke({24,-58},{60,-54},{31,-20}, 6, mint);
        for (float s : {-1.f,1.f}) {
            const float y = s*8;
            m.ring({s*26,-20+y}, 19, 7, brass);
            m.line({s*26,-4+y},{s*26,45+y}, 8, brass);
            m.line({s*23,29+y},{s*40,29+y}, 7, brass);
            m.line({s*23,42+y},{s*40,42+y}, 7, brass);
        }
    } else if (speaker == "Dispatch desk") {
        // Amina's seven red pencils, kept together by their paper band.
        for (int i = -3; i <= 3; ++i) {
            const float x = 11.f*i, top = -33.f + 7.f*(i%3);
            m.line({x,43},{x,top}, 10, clay);
            m.line({x-2,39},{x-2,top}, 2, rgb(0xfc947c));
            m.tri({x-5,top},{x+5,top},{x,top-14}, brass);
            m.tri({x-2,top-9},{x+2,top-9},{x,top-15}, ink);
        }
        m.line({-40,9},{40,9}, 29, ivory);
        m.sparkle({0,9}, 13, sea);
    } else if (speaker == "Fig Orchard" || speaker == "Under the Fig Trees") {
        m.stroke({0,56},{2,8},{-26,-30}, 11, brass);
        m.line({-3,12},{30,-12}, 7, brass);
        for (Vec p : {Vec{-39,0}, Vec{-24,-27}, Vec{2,-37}, Vec{31,-23}, Vec{41,1}}) {
            m.dot(p, 21, sea);
            m.dot(p+Vec{-4,-4}, 14, mint);
            m.dot(p+Vec{2,10}, 6, brass);
        }
        m.line({-32,52},{32,52}, 4, ivory);
    } else {
        m.poly(clay, {{-38,-41},{25,-54},{43,39},{-25,51}});
        m.poly(ivory, {{-37,-48},{34,-48},{34,43},{-37,43}});
        m.line({-24,-31},{14,-31}, 6, clay);
        for (float y : {-15.f, -3.f, 9.f}) m.line({-24,y},{17,y}, 3, sky);
        m.stroke({-25,30},{-7,7},{-13,30}, 3, sea);
        m.line({-15,30},{1,23}, 3, sea);
        m.dot({20,27}, 14, clay);
        m.sparkle({20,27}, 10, brass);
        m.line({29,5},{49,-49}, 9, brass);
        m.line({48,-46},{51,-54}, 9, clay);
        m.tri({24,3},{34,7},{23,19}, ink);
    }
}

} // namespace

void drawPortrait(std::string_view speaker, Rectangle area) {
    const float size = std::min(area.width, area.height);
    if (size <= 0) return;
    const Miniature m{{area.x + area.width*.5f, area.y + area.height*.5f}, size/200};
    const Portrait* subject = nullptr;
    for (const Portrait& p : cast) {
        if (p.name == speaker) { subject = &p; break; }
    }
    m.dot({}, 100, ink);
    m.ring({}, 98, 3, brass);
    m.dot({}, 89, subject ? subject->field : sky);
    m.sparkle({-67,-23}, 9, brass);
    m.sparkle({66,-32}, 6, ivory);
    m.sparkle({72,-15}, 4, mint);
    if (subject) {
        bust(m, *subject);
        silhouette(m, *subject);
        features(m, *subject);
        headwear(m, *subject);
    } else {
        vignette(m, speaker);
    }
    m.ring({}, 92, 2, rgb(0xbf9554));
    m.sparkle({0,-94}, 6, ivory);
}

} // namespace safira
