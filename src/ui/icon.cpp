#include "safira/icon.hpp"
#include "safira/base.hpp"
#include <raylib.h>

namespace safira {
namespace {

// Draw in 128-unit design coordinates. This master divides evenly into the
// common desktop icon sizes, so even the smallest one has clean silhouettes.
constexpr int masterSize = 384;
constexpr Color navy{4,23,37,255}, glass{14,52,67,255}, teal{7,127,134,255};
constexpr Color mint{109,252,226,255}, gold{255,185,53,255}, cream{255,248,212,255};
constexpr Color coral{255,98,69,255};

Color mix(Color a, Color b, float t) {
    t = std::clamp(t,0.f,1.f);
    const auto channel = [t](int lo, int hi) {
        return static_cast<unsigned char>(lo+(hi-lo)*t+.5f);
    };
    return {channel(a.r,b.r),channel(a.g,b.g),channel(a.b,b.b),255};
}
bool circle(Vec p, Vec center, float r) { return lengthSq(p-center)<=r*r; }
bool rounded(Vec p, Rect bounds, float r) {
    return circle(p,{std::clamp(p.x,bounds.x+r,bounds.x+bounds.w-r),
                     std::clamp(p.y,bounds.y+r,bounds.y+bounds.h-r)},r);
}
bool stripe(Vec p, Vec a, Vec b, float r) {
    const Vec d = b-a;
    return circle(p,a+d*std::clamp(dot(p-a,d)/dot(d,d),0.f,1.f),r);
}
bool sparkle(Vec p, Vec center, float r) {
    const Vec d = p-center;
    return std::abs(d.x)+std::abs(d.y)*.8f<r && std::abs(d.x*d.y)<.1f*r*r;
}

Color artwork(Vec p) {
    if (!rounded(p,{1,1,126,126},28)) return {0,0,0,0};
    if (!rounded(p,{4,4,120,120},25)) return mix(mint,teal,p.y/110);
    Color color = mix({13,80,89,255},navy,p.y/93);
    if (sparkle(p,{22,31},7) || sparkle(p,{104,37},8)) color = cream;
    if (sparkle(p,{91,15},3) || sparkle(p,{30,16},3)) color = gold;

    // A brass envelope, tilted above the roof like the seal on the title sign.
    const Vec offset = p-Vec{63,35};
    const Vec q{.991f*offset.x-.133f*offset.y,.133f*offset.x+.991f*offset.y};
    if (rounded(q,{-31,-19,62,38},5)) {
        color = mix({255,211,91,255},{234,116,26,255},(q.y+19)/30);
        const float fold = q.y+std::abs(q.x)*.63f;
        if (fold<5) color = navy;
        if (fold<.7f) color = mix(cream,gold,(q.y+19)/20);
        if (circle(q,{0,2},6)) color = navy;
        if (circle(q,{0,2},3.7f)) color = coral;
    }

    // Rising strokes off the rear of the coupe.
    if (stripe(p,{13,54},{27,54},1.8f) || stripe(p,{18,62},{24,62},1.5f)) color = mint;
    const Vec ground = p-Vec{64,105};
    if (ground.x*ground.x/2304+ground.y*ground.y/40<1) color = {1,14,25,255};

    // Taper the cabin above the belt line, leaving a small windshield pillar.
    const float s = std::clamp((p.y-49)/23,0.f,1.f);
    const float left = 44-19*s, rightEdge = 77+21*s;
    if (p.y>44 && p.y<79 && p.x>left-5 && p.x<rightEdge+5) color = navy;
    if (p.y>48 && p.y<76 && p.x>left && p.x<rightEdge) color = mint;
    if (p.y>53 && p.y<71 && p.x>left+7 && p.x<rightEdge-8 && std::abs(p.x-56)>2.5f) {
        color = mix(glass,{32,110,134,255},(p.y-53)/18);
        const float shine = p.x+p.y*.7f;
        if (shine>105 && shine<111) color = {98,180,186,255};
    }

    // The body, bright shoulder, bumper and lamps.
    if (rounded(p,{8,67,112,33},12)) color = navy;
    if (rounded(p,{11,70,106,25},9)) {
        color = mix({44,227,199,255},{3,148,158,255},(p.y-73)/17);
        if (p.y<73) color = mint;
        if (p.y>88) color = teal;
    }
    if (rounded(p,{104,76,12,7},3)) color = cream;
    if (rounded(p,{11,77,9,7},3)) color = coral;
    if (stripe(p,{52,89},{76,89},1.7f)) color = mint;
    if (stripe(p,{58,77},{63,77},1.2f)) color = glass;
    for (Vec hub : {Vec{33,94},Vec{94,94}}) {
        if (circle(p,hub,16)) color = navy;
        if (circle(p,hub,10)) color = cream;
        if (circle(p,hub,6)) color = glass;
        if (circle(p,hub,3)) color = gold;
    }
    return color;
}

// Average covered samples in straight alpha for the native window system.
Image reduce(const std::vector<Color>& source, int size) {
    const int step = masterSize/size;
    Image image = GenImageColor(size,size,BLANK);
    auto* pixels = static_cast<Color*>(image.data);
    if (!pixels) return image;
    for (int y=0; y<size; ++y) {
        for (int x=0; x<size; ++x) {
            int r=0, g=0, b=0, count=0;
            for (int j=0; j<step; ++j) {
                for (int i=0; i<step; ++i) {
                    const auto c = source[(step*y+j)*masterSize+step*x+i];
                    if (!c.a) continue;
                    r+=c.r;
                    g+=c.g;
                    b+=c.b;
                    ++count;
                }
            }
            if (!count) continue;
            pixels[y*size+x] = {static_cast<unsigned char>(r/count),
                               static_cast<unsigned char>(g/count),
                               static_cast<unsigned char>(b/count),
                               static_cast<unsigned char>(255*count/(step*step))};
        }
    }
    return image;
}

} // namespace

void setGameIcon() {
    std::vector<Color> master(masterSize*masterSize);
    for (int y=0; y<masterSize; ++y) {
        for (int x=0; x<masterSize; ++x) {
            master[y*masterSize+x] = artwork(Vec{x+.5f,y+.5f}*(128.f/masterSize));
        }
    }
    constexpr int sizes[]{128,64,48,32,24,16};
    Image icons[6]{};
    int count=0;
    for (int size : sizes) {
        auto icon = reduce(master,size);
        if (icon.data) icons[count++] = icon;
    }
    if (count>0) SetWindowIcons(icons,count);
    for (int i=0; i<count; ++i) UnloadImage(icons[i]);
}

} // namespace safira
