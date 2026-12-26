#include "safira/guide.hpp"
#include "safira/portraits.hpp"
#include "safira/ui.hpp"

#include <iterator>

namespace safira {
namespace {

constexpr Color ink{6,29,39,255}, deep{9,42,52,255}, teal{12,67,75,255};
constexpr Color brass{255,198,93,255}, coral{255,126,100,255}, mint{106,233,207,255};
constexpr Color cream{255,245,219,255}, cool{179,213,214,255}, paper{250,237,205,255};
constexpr Color terracotta{178,76,49,255}, sand{244,179,111,255}, copper{157,78,49,255};
constexpr Color sea{28,117,122,255}, pine{11,88,87,255}, jade{49,161,153,255};
constexpr Color night{16,49,77,255}, shadow{33,42,58,255}, berry{121,51,58,255};

struct Page {
    const char* word;
    const char* meaning;
    const char* landmark;
    std::array<const char*,4> explanation;
    std::array<const char*,3> note;
};

// Deliberate line breaks keep names and phrases together at all canvas scales.
constexpr Page pages[] = {
    {"Sabil", "Water for the road", "SABIL FOUNTAIN",
        {"A sabil offers free drinking water to anyone",
         "passing by. In Safira, a cistern under the square",
         "feeds the fountain. Huda knows every pipe,",
         "right down to the little bend behind the tap."},
        {"When I was small, Mama lifted me up",
         "to reach the cup. I thought the chain",
         "was there to keep it from sailing away."}},
    {"Waqf", "An endowment", "SAILCLOTH WAREHOUSE",
        {"A waqf sets property aside for a purpose.",
         "Zaynab the sailmaker left her warehouse",
         "to support the sabil. Mariam, a trustee,",
         "makes sure its rent pays for water and repairs."},
        {"From the pier you can see bolts of",
         "canvas through the doors. I like knowing",
         "those sails keep our fountain running."}},
    {"Sadaqah", "A willing gift", "SESAME BAKERY",
        {"Muslims often use the word sadaqah for",
         "voluntary charity. It can be a gift of food,",
         "a few coins, or a kindness as simple as",
         "helping a neighbor carry a heavy basket."},
        {"Idris ties white thread to the baskets",
         "that need walking up the stairs. He",
         "always sends the bread up warm."}},
    {"Masjid", "A place of prayer", "AL-NUR MOSQUE",
        {"Masjid is the Arabic word for mosque.",
         "Muslims pray facing the Kaaba in Mecca.",
         "At Al-Nur, shoes stay by the door. Outside",
         "the prayer hall, friends linger in the shade."},
        {"I can pick out my aunt's sandals",
         "from across the courtyard. She's had",
         "the same pair resoled three times."}},
    {"Amanah", "Something held in trust", "SAFIRA DISPATCH",
        {"An amanah is something entrusted to you.",
         "It might be a set of keys, a responsibility",
         "or a confidence. In Muslim life, keeping that",
         "trust is part of how people care for each other."},
        {"Mama used to put the post box keys",
         "in my hands with both of hers. I still",
         "hand over parcels the same way."}},
    {"Shura", "Consultation", "CITY COUNCIL",
        {"Shura is the Islamic principle of consulting",
         "one another over shared affairs. In Safira,",
         "a council hearing gives the people who use",
         "a public service a chance to shape it."},
        {"Yunus keeps a chair near the door.",
         "The night crew can slip in after work",
         "and still have a place at the table."}}
};

Color fade(Color c, unsigned char a) {
    c.a = a;
    return c;
}

void type(const char* text, float x, float y, float size, float limit,
          Color col, float anchor = 0, float tracking = .35f) {
    const auto font = uiFont();
    const float w = MeasureTextEx(font,text,size,tracking).x;
    const float fit = w > limit ? limit / w : 1.f;
    DrawTextEx(font,text,{std::round(x - anchor*w*fit),std::round(y - .5f*size*fit)},
               size*fit,tracking*fit,col);
}

// Fit a whole paragraph at one size, including under the fallback font.
template<std::size_t N>
void paragraph(const std::array<const char*,N>& lines, Vec start, float size,
               float step, float space, Color col) {
    const auto font = uiFont();
    float width = space;
    for (const auto line : lines) {
        width = std::max(width,MeasureTextEx(font,line,size,.35f).x);
    }
    const float fit = space/width;
    for (const auto line : lines) {
        type(line,start.x,start.y,size*fit,space,col,0,.35f*fit);
        start.y += step;
    }
}

// The pictures use a common 416 x 424 print area with x = 0 on its axis.
// Shift the same primitives back to page coordinates for the binding and keys.
struct Print {
    float x{}, y{};
    Vector2 at(Vec p) const { return {x+p.x,y+p.y}; }
    void box(float l, float t, float w, float h, Color c, float r = 0) const {
        if (r <= 0) DrawRectangleRec({x+l,y+t,w,h},c);
        else DrawRectangleRounded({x+l,y+t,w,h},std::min(1.f,2*r/std::min(w,h)),8,c);
    }
    void line(Vec a, Vec b, float w, Color c) const {
        DrawLineEx(at(a),at(b),w,c);
    }
    void dot(Vec p, float r, Color c) const {
        DrawCircleV(at(p),r,c);
    }
    void oval(Vec p, float w, float h, Color c) const {
        DrawEllipse(int(x+p.x),int(y+p.y),w,h,c);
    }
    void ring(Vec p, float r, float w, Color c) const {
        DrawRing(at(p),r-w,r,0,360,48,c);
    }
    void triangle(Vec a, Vec b, Vec c, Color fill) const {
        if (safira::dot(right(b-a),c-a) > 0) std::swap(b,c);
        DrawTriangle(at(a),at(b),at(c),fill);
    }
    void quad(Vec a, Vec b, Vec c, Vec d, Color fill) const {
        triangle(a,b,c,fill);
        triangle(a,c,d,fill);
    }
    void curve(Vec a, Vec b, Vec c, float w, Color color) const {
        Vec from = a;
        for (int i = 1; i <= 16; ++i) {
            const float t = i/16.f;
            const Vec to = a*((1-t)*(1-t)) + b*(2*t*(1-t)) + c*(t*t);
            line(from,to,w,color);
            from = to;
        }
    }
    void rosette(Vec p, float r, Color color) const {
        for (int i = 0; i < 8; ++i) {
            const Vec a = direction(i*pi/4)*r;
            const Vec b = right(a)*.23f;
            quad(p-b,p+a,p+b,p-a*.1f,color);
        }
    }
    void arch(float cx, float base, float radius, float height, Color c) const {
        dot({cx,base-height+radius},radius,c);
        box(cx-radius,base-height+radius,2*radius,height-radius,c);
    }
};

constexpr Print page{}, picture{307,114};

// Both arcs meet at the tips, leaving the changing sky visible inside the
// crescent. Local x runs toward the unlit part of the moon.
void crescent(Vec center, float radius) {
    constexpr float tilt = -.74f;
    const Vec offset = direction(tilt)*(.52f*radius);
    const float angle = std::acos(.26f);
    Vec outer{}, inner{};
    for (int i = 0; i <= 32; ++i) {
        const float t = i/16.f-1;
        const Vec a = center + direction(tilt+pi+(pi-angle)*t)*radius;
        const Vec b = center + offset + direction(tilt+pi+angle*t)*radius;
        if (i) picture.quad(outer,a,b,inner,cream);
        outer = a;
        inner = b;
    }
}

void sky(Color top, Color bottom, bool dusk, Vec moon = {75,84}) {
    DrawRectangleGradientV(99,114,416,424,top,bottom);
    if (dusk) {
        crescent(moon,24);
        for (int i = 0; i < 16; ++i) {
            const Vec p{float((i*113)%291-145),float(34+(i*47)%101)};
            if (distance(p,moon) > 33) picture.rosette(p,i%3 ? 2.f : 5.f,cream);
        }
    } else {
        picture.dot({-87,100},47,fade(cream,41));
        picture.dot({-87,100},39,cream);
        for (int i = 0; i < 3; ++i) {
            const Vec p{66.f + 29*i,84.f + (i%2 ? 5 : -17)};
            for (float side : {-1.f,1.f}) {
                picture.curve(p,p+Vec{3*side,-8},p+Vec{12*side,-6},2.4f,teal);
            }
        }
    }
}

void silhouette(float base, Color color) {
    const auto& p = picture;
    for (int i = 0; i < 13; ++i) {
        const float x = -208.f + i*32;
        const float h = 20.f + (i*31)%53;
        p.box(x,base-h,32,h,color);
        if (i%4 == 1) p.dot({x+16,base-h},16,color);
        if (i%5 == 2) p.box(x+3,base-h-14,14,14,color);
        if (i%3) {
            p.box(x+9,base-h+8,4,8,sand);
            p.box(x+20,base-h+8,4,8,sand);
        }
    }
}

void water(float top, float seconds) {
    const auto& p = picture;
    p.box(-208,top,416,424-top,pine);
    for (int i = 0; i < 9; ++i) {
        const float y = top + (424-top)*(i+.5f)/9;
        const float drift = 7*std::sin(seconds*.75f+i);
        for (int j = 0; j < 4; ++j) {
            const float x = -187.f + j*95 + drift + (i*33+j*7)%22;
            p.line({x,y},{x+20+(i*17+j*5)%36,y},i%2 ? 2.f : 3.f,j==1 && i%3 ? sand : jade);
        }
    }
}

void fountain(float seconds) {
    const auto& p = picture;
    sky(sea,sand,false);
    silhouette(251,teal);
    p.box(-208,251,416,173,pine);
    // A scalloped tile surround, marble coping and a hammered copper spout.
    p.arch(0,375,132,303,terracotta);
    p.arch(0,375,125,296,sand);
    p.arch(0,375,112,283,cream);
    p.arch(0,375,102,273,teal);
    p.arch(0,375,95,266,sea);
    for (int i = -3; i <= 3; ++i) {
        for (int j = 0; j < 6; ++j) {
            if (!j && std::abs(i)>1) continue;
            const Vec pt{i*26.f,136.f+33*j};
            p.rosette(pt,11,j%2 ? pine : jade);
            p.dot(pt,2.2f,cream);
        }
    }
    for (float side : {-1.f,1.f}) {
        const float x = 120*side;
        p.box(x-19,202,38,128,cream);
        p.box(x+2,202,14,128,sand);
        for (float y : {191.f,310.f}) {
            p.box(x-25,y,50,15,copper);
            p.box(x-25,y+3,50,6,brass);
        }
    }
    p.rosette({0,211},53,ink);
    p.rosette({0,211},47,brass);
    p.dot({0,211},27,copper);
    p.ring({0,211},24,2,cream);
    p.box(-10,194,20,48,copper,8);
    p.box(-11,206,21,31,brass,8);
    p.box(-18,190,36,7,brass,3);
    p.oval({0,238},11,5,copper);
    p.oval({0,238},6,3,ink);
    p.box(-176,339,352,60,copper);
    p.oval({0,398},176,18,copper);
    p.oval({0,370},176,18,sand);
    p.box(-176,339,352,31,sand);
    p.oval({0,339},176,24,cream);
    p.oval({0,339},158,16,pine);
    for (float offset : {0.f,.5f}) {
        const float t = std::fmod(seconds*.7f+offset,1.f);
        p.oval({0,339},46*t+7,6*t+1,mint);
        p.oval({0,339},46*t+4,6*t,pine);
    }
    p.curve({0,239},{-3,285},{0,338},4,mint);
    p.line({-1,253},{-2,294},1.5f,cream);
    // Chain and drinking cup set on the rim.
    for (int i = 0; i < 14; ++i) {
        const float t = i/13.f;
        p.ring({134-63*t,228+64*t+28*std::sin(pi*t)},4.7f,2,brass);
    }
    p.ring({101,308},14,5,copper);
    p.quad({52,291},{99,291},{92,328},{59,328},copper);
    p.quad({52,291},{79,291},{78,328},{59,328},brass);
    p.oval({75,291},24,6,cream);
    p.oval({75,291},20,4,copper);
}

void warehouse(float seconds) {
    const auto& p = picture;
    sky(coral,brass,false);
    silhouette(273,terracotta);
    p.box(-208,273,416,43,teal);
    water(316,seconds);
    // Sunlit gable and the darker return wall, overlooking the harbor.
    p.box(-168,196,219,103,sand);
    p.box(51,196,126,103,copper);
    p.triangle({-168,196},{-59,128},{51,196},cream);
    p.quad({-59,128},{62,128},{184,196},{51,196},terracotta);
    for (int i = 0; i < 8; ++i) {
        p.line({-49.f+i*15,131},{62.f+i*15,195},2,berry);
    }
    p.line({-180,201},{-59,125},8,berry);
    p.line({-59,125},{63,201},8,berry);
    p.dot({-59,172},13,teal);
    p.ring({-59,172},14,3,copper);
    p.line({-70,172},{-48,172},2,cream);
    p.line({-59,161},{-59,183},2,cream);
    for (float x : {-137.f,19.f,79.f,115.f,151.f}) {
        p.arch(x,255,12,39,cream);
        p.arch(x,252,9,33,teal);
        p.line({x,219},{x,252},2,cream);
    }
    p.arch(-59,299,45,100,terracotta);
    p.arch(-59,299,38,92,ink);
    for (int i = 0; i < 4; ++i) {
        const float x = -82.f+15*i;
        const float h = i%2 ? 57.f : 45.f;
        p.box(x-6,299-h,12,h,i%2 ? jade : sand);
        p.oval({x,299-h},6,3,cream);
        p.oval({x,299-h},3,1.7f,copper);
    }
    p.box(-208,299,416,8,cream);
    for (int i = 0; i < 9; ++i) p.box(-193.f+47*i,308,10,17,ink);
    const float dy = 3*std::sin(seconds*1.3f);
    p.line({65,206+dy},{65,372+dy},4,ink);
    p.triangle({58,220+dy},{58,340+dy},{-48,340+dy},cream);
    p.triangle({73,257+dy},{154,340+dy},{73,340+dy},brass);
    p.triangle({58,225+dy},{58,340+dy},{36,340+dy},sand);
    p.triangle({66,206+dy},{66,226+dy},{105,216+dy},teal);
    p.quad({-74,352+dy},{176,352+dy},{145,382+dy},{-39,382+dy},ink);
    p.line({-73,352+dy},{175,352+dy},5,coral);
    for (int i = 0; i < 6; ++i) p.dot({-21.f+i*27,367+dy},4,cream);
}

void bakery(float seconds) {
    const auto& p = picture;
    sky(terracotta,brass,false);
    silhouette(335,copper);
    p.box(-208,335,416,89,shadow);
    p.arch(0,335,162,252,sand);
    p.arch(0,335,147,236,berry);
    p.arch(0,335,131,219,shadow);
    p.arch(0,335,105,178,copper);
    // An oven lit from below, with the rolls under a striped awning.
    for (int i = 0; i < 7; ++i) {
        const float x = -76.f+25*i;
        const float flicker = 5*std::sin(seconds*1.6f+i);
        p.oval({x,253},21,26,coral);
        p.triangle({x-20,248},{x-7+flicker,196+flicker+std::abs(x)*.4f},{x+20,248},coral);
        p.oval({x,257},12,22,brass);
    }
    for (int i = 0; i < 11; ++i) {
        const float x = 33.f*(i-5);
        const Color stripe = i%2 ? cream : terracotta;
        p.quad({.66f*(x-17),78},{.66f*(x+17),78},{x+17,148},{x-17,148},stripe);
        p.dot({x,148},16.5f,i%2 ? sand : berry);
        p.box(x-16.5f,147,33,4,stripe);
    }
    p.box(-117,70,234,10,copper,4);
    p.box(-115,73,230,4,brass);
    p.oval({0,393},176,18,ink);
    p.quad({-161,313},{161,313},{132,390},{-132,390},copper);
    for (int i = 0; i < 5; ++i) {
        const float x = 150.f-i*5;
        p.line({-x,328.f+13*i},{x,328.f+13*i},5,sand);
    }
    for (int i = -5; i < 6; ++i) p.line({29.f*i,315},{25.f*i,390},7,terracotta);
    p.oval({0,312},164,31,berry);
    // A white thread tied to the handle identifies the doorstep baskets.
    p.curve({-142,302},{0,51},{142,302},11,copper);
    p.curve({-142,302},{0,51},{142,302},3,brass);
    p.curve({-98,239},{-155,205},{-133,239},3,cream);
    p.curve({-133,239},{-118,245},{-98,239},3,cream);
    p.curve({-98,239},{-84,206},{-120,201},3,cream);
    p.curve({-120,201},{-134,217},{-98,239},3,cream);
    p.curve({-98,239},{-147,256},{-138,302},3,cream);
    for (int i = 0; i < 5; ++i) {
        const Vec center{i < 2 ? -51.f+i*102 : -91.f+(i-2)*91,i < 2 ? 255.f : 295.f};
        p.oval(center,50,35,terracotta);
        p.oval(center-Vec{3,5},46,30,brass);
        p.oval(center-Vec{6,10},41,25,sand);
        for (int j = 0; j < 16; ++j) {
            const Vec seed = center + Vec{float((j*17)%57-27),float((j*7)%28-19)};
            p.line(seed,seed+Vec{4,2},2.5f,cream);
        }
        for (float offset : {-16.f,0.f,16.f}) {
            const Vec v = center + Vec{offset,-5};
            p.curve(v-Vec{0,21},v+Vec{-14,3},v+Vec{1,13},3,copper);
        }
    }
    p.curve({-162,310},{0,362},{162,310},11,sand);
    p.curve({-162,308},{0,361},{162,308},3,brass);
}

void mosque(float seconds) {
    const auto& p = picture;
    sky(night,coral,true);
    silhouette(307,shadow);
    // Two slender minarets with shaded balconies and a ribbed dome.
    for (float side : {-1.f,1.f}) {
        const float x = 144*side;
        p.box(x-12,135,24,183,sand);
        p.box(x-11,135,12,183,cream);
        p.triangle({x-15,137},{x,78},{x+15,137},jade);
        p.triangle({x-15,137},{x,78},{x,137},mint);
        p.line({x,78},{x,70},2,brass);
        p.dot({x,72},3,brass);
        for (float y : {159.f,219.f}) {
            p.arch(x,y,4,18,teal);
            p.box(x-19,y,38,8,brass);
            p.quad({x-20,y+8},{x+20,y+8},{x+10,y+17},{x-10,y+17},copper);
        }
    }
    p.line({-13,99},{-13,139},3,brass);
    p.dot({-13,110},5,brass);
    p.dot({-13,121},7,brass);
    p.dot({-13,225},98,pine);
    p.oval({-24,225},86,97,jade);
    for (int i = -3; i <= 3; ++i) {
        const float x = -13.f+i*30;
        p.curve({-13,127},{x,148},{x,220},2,i>1 ? pine : mint);
    }
    p.box(-122,219,218,69,sand);
    p.box(-127,217,228,8,brass);
    for (int i = 0; i < 9; ++i) {
        p.arch(-106.f+i*23,260,7,28,teal);
        p.arch(-106.f+i*23,258,4,21,cream);
    }
    p.box(-208,270,416,92,cream);
    p.box(-208,265,416,10,terracotta);
    p.box(-208,276,416,6,brass);
    p.box(-208,362,416,62,sand);
    for (int i = -3; i <= 3; ++i) {
        const float x = 59.f*i;
        p.arch(x,362,24,71,copper);
        p.arch(x+1,362,21,66,teal);
        p.arch(x+4,362,15,50,night);
        p.line({x,299},{x,315},1.5f,brass);
        p.dot({x,319},11+1.5f*std::sin(seconds+i),fade(brass,36));
        p.oval({x,319},4,7,brass);
        p.line({x-20,362},{x+25,412},4,copper);
    }
    p.oval({0,395},113,22,copper);
    p.oval({0,389},113,20,cream);
    p.oval({0,389},101,14,sea);
    p.oval({0,388},53,6,jade);
    p.oval({0,387},48,5,sea);
    p.box(-10,370,20,17,sand);
    p.oval({0,369},26,8,cream);
    p.oval({0,369},21,5,jade);
}

void desk(float seconds) {
    const auto& p = picture;
    sky(jade,cream,false);
    silhouette(235,sea);
    p.box(-208,235,416,189,copper);
    p.box(-208,233,416,8,brass);
    for (int i = 0; i < 8; ++i) {
        const float y = 252.f+i*21;
        p.line({-206,y},{206,y},2,terracotta);
    }
    // Two layers of folded stationery, with the office seal on the flap.
    const Vec a{-163,184}, b{81,157}, c{100,316}, d{-144,343};
    p.quad(a+Vec{8,13},b+Vec{8,13},c+Vec{8,13},d+Vec{8,13},berry);
    p.quad(a,b,c,d,paper);
    p.triangle(a,d,{-25,237},sand);
    p.triangle(b,c,{-25,237},sand);
    p.triangle(d,{-25,220},c,paper);
    p.triangle(a,b,{-27,275},cream);
    p.dot({-27,272},28,berry);
    p.dot({-27,269},25,terracotta);
    p.ring({-27,269},21,2,coral);
    p.rosette({-27,269},16,brass);
    p.dot({-27,269},4,cream);
    // A brass key ring on the dispatch desk.
    p.ring({104,282},42,7,berry);
    p.ring({102,279},42,5,brass);
    p.ring({101,278},41,2,cream);
    const auto key = [&](Vec from, Vec to, Color metal) {
        const Vec u = unit(to-from), n = right(u);
        p.line(from,to,13,berry);
        p.line(from,to,10,metal);
        p.line(from+n*3,to+n*3,2,cream);
        p.ring(from,21,10,berry);
        p.ring(from-Vec{1,2},20,7,metal);
        for (float f : {4.f,20.f}) {
            p.line(to-u*f,to-u*f-n*20,10,metal);
        }
    };
    key({131,307},{168,397},sand);
    key({78,310},{-7,393},brass);
    p.rosette({114,241},9+2*std::sin(seconds),cream);
    p.line({-178,380},{-35,354},11,berry);
    p.line({-178,377},{-35,351},10,coral);
    p.line({-178,375},{-35,349},2,cream);
    p.triangle({-37,346},{-14,347},{-35,356},sand);
    p.triangle({-22,346},{-13,347},{-21,351},ink);
}

void council(float seconds) {
    const auto& p = picture;
    sky(night,coral,true,{119,80});
    silhouette(237,shadow);
    // A colonnade at dusk and lamplight on an open meeting table.
    p.box(-208,237,416,187,pine);
    for (float x : {-155.f,155.f}) {
        p.box(x-22,112,44,192,sand);
        p.box(x-22,112,19,192,cream);
        for (float y : {107.f,286.f}) {
            p.box(x-33,y,66,12,copper);
            p.box(x-33,y,66,5,brass);
        }
    }
    for (int i = -1; i <= 1; ++i) {
        const float x = i*78.f;
        const float y = i ? 150.f : 112.f;
        p.line({x,5},{x,y},2,brass);
        p.dot({x,y},36+2*std::sin(seconds+i),fade(brass,25));
        p.quad({x-16,y},{x,y-26},{x+16,y},{x,y+26},brass);
        p.oval({x,y},7,15,cream);
        p.line({x-14,y},{x+14,y},3,copper);
        p.dot({x,y+29},4,brass);
    }
    for (float x : {-80.f,0.f,80.f}) {
        p.arch(x,314,35,112,copper);
        p.arch(x,309,30,100,terracotta);
        p.rosette({x,239},18,sand);
        p.dot({x,239},4,cream);
    }
    p.oval({0,340},187,72,shadow);
    p.oval({0,324},187,72,copper);
    p.oval({0,315},187,72,sand);
    p.oval({0,315},178,65,teal);
    p.oval({0,315},173,61,sea);
    for (float x : {-91.f,91.f}) {
        p.oval({x,308},35,10,pine);
        p.oval({x,305},30,8,cream);
        p.quad({x-15,276},{x+15,276},{x+10,304},{x-10,304},copper);
        p.oval({x,276},16,5,cream);
        p.oval({x,276},13,3,berry);
        p.line({x-10,279},{x-7,302},2,cream);
        const float drift = 5*std::sin(seconds+x);
        p.curve({x,268},{x-12,255},{x+drift,240},2,fade(cream,155));
    }
    p.quad({-69,325},{39,314},{71,350},{-35,365},sand);
    p.quad({-70,322},{38,311},{70,347},{-36,362},cream);
    for (int i = 0; i < 3; ++i) {
        p.line({-43.f+9*i,331.f+9*i},{20.f+9*i,324.f+9*i},2,copper);
    }
    p.oval({121,384},46,38,copper);
    p.box(75,384,92,40,copper);
    p.oval({121,387},40,35,terracotta);
    p.box(81,387,80,37,terracotta);
    p.rosette({121,388},21,brass);
    p.dot({121,388},4,cream);
}

void frame() {
    const auto& p = picture;
    for (float side : {-1.f,1.f}) {
        // Deliberately draw the cutout instead of using a window-space
        // scissor. The arch then scales with the game's render texture.
        Vec last{0,0};
        for (int i = 1; i <= 40; ++i) {
            const float t = i/40.f;
            const Vec end{side*208*(2*t-t*t),115*t+42*t*t};
            p.quad({last.x,-1},{end.x,-1},end,last,deep);
            p.line(last,end,3,brass);
            last = end;
        }
        p.line(last,{208*side,424},3,brass);
        p.line({0,424},{209*side,424},3,brass);
        const Vec accent{174*side,34};
        p.rosette(accent,31,teal);
        p.rosette(accent,23,brass);
        p.dot(accent,9,deep);
        p.dot(accent,5,coral);
        p.rosette({117*side,17},6,jade);
        p.rosette({197*side,78},6,jade);
        for (float y : {169.f,406.f}) {
            p.rosette({208*side,y},10,brass);
            p.dot({208*side,y},3,deep);
        }
        p.rosette({191*side,461},9,brass);
        p.line({183*side,461},{159*side,461},1.5f,brass);
    }
}

void binding() {
    DrawRectangleGradientV(0,0,1280,720,ink,deep);
    for (int i = 0; i < 15; ++i) {
        const float y = i*53.f;
        for (float x : {14.f,1266.f}) {
            page.rosette({x,y},24,fade(jade,32));
            page.rosette({x+(x<640 ? 26 : -26),y+26},9,fade(jade,42));
        }
    }
    page.box(64,94,1152,535,fade(ink,166),11);
    page.box(67,91,1146,529,sand,8);
    page.box(67,86,1146,528,cream,8);
    page.box(543,87,669,525,paper,8);
    page.box(68,87,480,525,deep,8);
    page.box(527,87,21,525,deep);
    page.box(541,87,5,525,teal);
    page.box(548,87,3,525,sand);
    DrawRectangleGradientH(551,87,28,525,fade(copper,63),fade(copper,0));
    for (int i = 0; i < 19; ++i) page.box(535,100.f+i*27,2,11,fade(cream,90));
    page.box(1114,86,48,51,terracotta);
    page.triangle({1114,137},{1114,158},{1138,137},terracotta);
    page.triangle({1162,137},{1162,158},{1138,137},terracotta);
    page.rosette({1138,114},15,brass);
    page.dot({1138,114},4,cream);
}

void navigation(int index) {
    page.rosette({90,43},19,brass);
    page.dot({90,43},6,ink);
    page.dot({90,43},3,mint);
    type("City guide",123,43,31,340,cream);
    type("SAFIRA DISPATCH",1209,43,17,320,brass,1,3.5f);
    for (int i = 0; i < guideCount(); ++i) {
        const Vec p{540.f+i*40,43};
        if (i == index) {
            page.rosette(p,14,brass);
            page.dot(p,4,ink);
        } else {
            page.dot(p,4,teal);
            page.ring(p,5,1.5f,cool);
        }
    }
    const auto cap = [](float x, float width) {
        page.box(x,655,width,30,jade,6);
        page.box(x,652,width,30,cream,6);
    };
    const auto arrow = [&](float x, float side, const char* label) {
        cap(x,41);
        const Vec p{x+21,667};
        page.line(p-Vec{9,0},p+Vec{9,0},2.5f,ink);
        for (float sign : {-1.f,1.f}) {
            page.line(p+Vec{2*side,6*sign},p+Vec{10*side,0},2.5f,ink);
        }
        type(label,x+54,668,20,120,cool);
    };
    arrow(70,-1,"Previous");
    arrow(237,1,"Next");
    const std::string count = "0" + std::to_string(index+1) + "   /   0" + std::to_string(guideCount());
    type(count.c_str(),640,667,21,160,cream,.5f,1.2f);
    cap(1013,51);
    type("Esc",1038,667,17,43,ink,.5f);
    type("or",1086,667,18,27,cool,.5f);
    cap(1108,30);
    type("I",1123,667,18,22,ink,.5f);
    type("Back",1151,667,20,64,cool);
}
} // namespace

int guideCount() { return static_cast<int>(std::size(pages)); }

void drawGuide(int index, float seconds) {
    index = (index % guideCount() + guideCount()) % guideCount();
    const auto& entry = pages[index];
    binding();
    constexpr void (*pictures[])(float) = {fountain,warehouse,bakery,mosque,desk,council};
    static_assert(std::size(pictures) == std::size(pages));
    pictures[index](seconds);
    frame();
    type(entry.landmark,307,575,18,306,cream,.5f,2.65f);

    type(entry.word,601,162,65,482,ink);
    type(entry.meaning,603,221,29,542,pine);
    page.line({604,259},{1156,259},1.5f,fade(pine,78));
    page.rosette({1156,259},8,terracotta);
    paragraph(entry.explanation,{604,300},24,32,553,ink);

    page.box(594,442,574,134,fade(sand,60),12);
    drawPortrait("Layla",{608,458,101,101});
    type("LAYLA'S NOTES",725,468,16,416,berry,0,2.5f);
    paragraph(entry.note,{725,496},21,26,427,ink);
    navigation(index);
}
} // namespace safira
