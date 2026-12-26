#include "safira/fleet.hpp"
#include "safira/drive.hpp"
#include "safira/ui.hpp"
#include <cstdio>
#include <initializer_list>

namespace safira {
namespace {

constexpr Color rgb(unsigned c, unsigned char alpha = 255) {
    return {static_cast<unsigned char>(c >> 16), static_cast<unsigned char>(c >> 8),
            static_cast<unsigned char>(c), alpha};
}
constexpr Color ink = rgb(0x061d27), teal = rgb(0x0c434b), brass = rgb(0xffc65d),
                cream = rgb(0xfff5db), mint = rgb(0x6ae9cf), muted = rgb(0xb3d5d6),
                coral = rgb(0xff7e64), rule = rgb(0x376168), steel = rgb(0x435366),
                rubber = rgb(0x172130), chrome = rgb(0xccddd8), clayColor = rgb(0xbe533d);

Color mix(Color a, Color b, float t) {
    return {static_cast<unsigned char>(a.r + (b.r - a.r)*t),
            static_cast<unsigned char>(a.g + (b.g - a.g)*t),
            static_cast<unsigned char>(a.b + (b.b - a.b)*t), 255};
}
void box(Rect r, Color c, float rounding = 0) {
    Rectangle bounds{r.x,r.y,r.w,r.h};
    if (rounding > 0) DrawRectangleRounded(bounds, rounding, 8, c);
    else DrawRectangleRec(bounds, c);
}
void line(Vec a, Vec b, float thickness, Color c) {
    DrawLineEx({a.x,a.y}, {b.x,b.y}, thickness, c);
}
void tri(Vec a, Vec b, Vec c, Color color) {
    if (dot(right(b-a),c-a) > 0) std::swap(b,c);
    DrawTriangle({a.x,a.y},{b.x,b.y},{c.x,c.y},color);
}
void label(std::string_view text, float x, float y, float size, Color c, float anchor = 0,
           float spacing = 0.4f, float limit = 0) {
    const std::string value(text);
    const Font font = uiFont();
    const float width = MeasureTextEx(font,value.c_str(),size,spacing).x;
    const float factor = limit > 0 && width > limit ? limit/width : 1;
    const Vector2 origin{std::round(x - width*factor*anchor), std::round(y - size*factor*.5f)};
    DrawTextEx(font,value.c_str(),origin,size*factor,spacing*factor,c);
}
void sparkle(Vec p, float r, Color color) {
    for (int i = 0; i < 8; ++i) {
        const Vec a = direction(i*pi/4)*r;
        tri(p + a*(i%2 ? .65f : 1.f), p - right(a)*.21f, p + right(a)*.21f, color);
    }
}

// A print of the port at sunset. The small scale ripples move independently
// of the parked car, keeping the gallery useful when the simulation is paused.
void waterfront(float seconds) {
    DrawRectangleGradientV(56,105,731,235,rgb(0x4f9da9),rgb(0xffba78));
    DrawCircleV({633,219},75,rgb(0xffda91));
    DrawCircleV({633,219},64,rgb(0xffe5a7));
    for (int i = 0; i < 4; ++i) {
        box({567.f+4*i,226.f+i*11,132.f-i*8,2.f+i},rgb(0xe7ae81));
    }
    for (int i = 0; i < 3; ++i) {
        const float dx = 8*std::sin(seconds*.6f+i*2.f);
        const Vec bird{377.f+dx+i*42,152.f+i*9};
        const float dy = 5 + 2*std::sin(seconds*1.4f+i*.8f);
        line(bird, bird+Vec{-11,-dy}, 2, teal);
        line(bird, bird+Vec{11,-dy}, 2, teal);
    }
    constexpr Vec mountains[] = {{56,253},{89,266},{178,216},{234,242},{330,207},
                                 {422,259},{519,226},{609,261},{741,224},{787,240}};
    for (int i = 0; i < 9; ++i) {
        const Vec a = mountains[i], b = mountains[i+1];
        tri(a,b,{a.x,295},rgb(0x897c88));
        tri(b,{a.x,295},{b.x,295},rgb(0x897c88));
    }
    constexpr auto distant = rgb(0x586b7a);
    for (int i = 0; i < 24; ++i) {
        const float x = 56.f+i*30, rise = 17.f + (i*17)%33;
        box({x,293-rise,31,rise}, distant);
        if (i % 4 == 1) DrawCircleV({x+15,293-rise},15,distant);
        for (float off : {6.f,18.f}) box({x+off,299-rise,5,8},rgb(0xffcf8f));
    }
    DrawRectangleGradientV(56,293,731,85,rgb(0x287983),rgb(0x56ae9e));
    for (int i = 0; i < 30; ++i) {
        const float x = 88.f + (157*i)%640 + std::sin(seconds*.75f+i)*6;
        const float y = 299.f + (23*i)%70;
        line({x,y},{x+12+(i*11)%27,y},2,i%3 ? rgb(0x96d8bf) : rgb(0xffcc87));
    }
    // Lighthouse on the breakwater.
    box({693,281,94,12}, rgb(0x304f62));
    tri({670,293},{695,281},{699,293}, rgb(0x304f62));
    tri({718,188},{729,188},{709,281}, cream);
    tri({729,188},{709,281},{740,281}, rgb(0xe5bd9a));
    for (float y : {202.f,233.f}) line({715,y},{734,y},12,clayColor);
    box({707,182,35,7},ink);
    box({714,163,21,19},cream);
    box({720,163,9,19},brass);
    tri({708,163},{724,149},{740,163},clayColor);
    line({724,151},{724,134},2,ink);
    DrawCircleV({724,134},3,brass);
    // Fronds frame the left edge without crossing the roof line.
    const Color palm = rgb(0x204b51);
    line({112,380},{97,193},13,palm);
    for (Vec tip : {Vec{56,162},Vec{71,127},Vec{113,119},Vec{163,141},
                    Vec{189,185},Vec{157,222},Vec{61,234}}) {
        const Vec root{97,194}, elbow = (root+tip)*.5f-Vec{0,23};
        tri(root,elbow,tip,palm);
        tri(root,elbow+Vec{0,16},tip,palm);
    }
    box({56,374,731,105},rgb(0x264559));
    box({56,374,731,10},rgb(0xf4c184));
    line({56,398},{787,398},2,rgb(0x49707b));
    for (int i = 0; i < 7; ++i) {
        const float x = 72.f+i*106;
        line({x,460},{x+63,460},4,rgb(0x64888a));
    }
}

struct Print {
    Color color;
    // Silhouette coordinates in the side illustration, normalized to length 100.
    float back, roofBack, roofFront, front, height, belt, radius;
    std::string_view note;
};
constexpr int modelCount = static_cast<int>(Model::Count);
constexpr std::array<Print,modelCount> prints{{
    {rgb(0x099998), 6,16,60,77,38,23, 8.5f, "Tight steering for the lanes of the Medina."},
    {rgb(0xf7b533),15,28,60,75,34,21, 7.8f, "A brisk ride from the station to the pier."},
    {rgb(0xe9d1ad), 3, 7,74,86,41,22, 7.5f, "Leave extra room for turns in narrow streets."},
    {rgb(0xde6842),35,39,63,76,36,22, 8.3f, "Take wide turns with the long cargo bed."},
    {rgb(0x9e5384),10,30,53,70,29,18, 7.8f, "The fastest car on the waterfront."},
    {rgb(0x5984af), 4,11,61,75,35,21, 7.8f, "A steady all-rounder for cross-city routes."}
}};

struct Illustration {
    Vec origin;
    float scale;
    Vec at(Vec p) const { return origin + Vec{p.x,-p.y}*scale; }
    void stroke(Vec a, Vec b, float width, Color c) const { line(at(a),at(b),width*scale,c); }
    void disc(Vec p, float r, Color c) const {
        const Vec q = at(p);
        DrawCircleV({q.x,q.y}, r*scale, c);
    }
    void panel(Color c, std::initializer_list<Vec> points) const {
        const Vec* v = points.begin();
        for (std::size_t i = 2; i < points.size(); ++i) tri(at(v[0]),at(v[i-1]),at(v[i]),c);
    }
    void rect(float x, float y, float w, float h, Color c, float rounding = 0) const {
        const Vec p = at({x,y+h});
        box({p.x,p.y,w*scale,h*scale},c,rounding);
    }
    void wheel(float x, float radius, bool detailed) const {
        const Vec center{x,radius};
        disc(center, radius+1.1f, ink);
        disc(center, radius, rubber);
        disc(center, radius*.67f, chrome);
        disc(center, radius*.54f, steel);
        if (detailed) {
            for (int i = 0; i < 6; ++i) {
                const Vec ray = direction(i*pi/3+.25f);
                stroke(center+ray*radius*.2f,center+ray*radius*.57f,1.13f,chrome);
            }
            disc(center,radius*.255f,rubber);
            disc(center,radius*.145f,brass);
        }
    }
};

void illustration(Model model, Vec baseline, float width, bool detailed) {
    const Print& p = prints[static_cast<int>(model)];
    const Illustration m{{baseline.x-width*.5f,baseline.y},width*.01f};
    const Color body = p.color, dark = mix(body,ink,.38f), light = mix(body,cream,.4f);
    const bool van = model == Model::Van, pickup = model == Model::Pickup;
    const bool coupe = model == Model::Coupe;
    const float y = p.belt, h = p.height, a = p.roofBack, b = p.roofFront;
    DrawEllipse(static_cast<int>(baseline.x),static_cast<int>(baseline.y),width*.51f,width*.019f,rgb(0x021322,190));
    // Cargo and roof fittings are behind the silhouette in this projection.
    if (pickup) {
        m.rect(18,y,14,8,rgb(0xbe7943));
        m.rect(24,y,2,8,cream);
        m.rect(18,y+6,14,2,brass);
        m.rect(3,y-1,32,2.3f,steel);
    } else if (coupe) {
        m.rect(4,y,2,3,ink);
        m.rect(1,y+2,12,1.8f,steel);
    } else if (model == Model::Wagon) {
        m.rect(15,h,39,2.2f,ink);
        m.rect(21,h+2,26,7,rgb(0xae5038),.5f);
        m.rect(21,h+5,26,1,brass);
        for (float x : {26.f,41.f}) m.rect(x,h+2,2,7,cream);
    } else if (model == Model::Taxi) {
        m.rect(36,h,14,1.4f,ink);
        m.rect(37,h+1,12,4,cream,.33f);
        for (int i = 0; i < 5; ++i) m.rect(38.f+2*i,h+1.f+(i%2),2,2,ink);
    }
    m.panel(body, {{p.back-2,y-1},{a-2,h-1},{a+3,h},{b,h},{p.front+2,y-1}});
    m.stroke({a+1,h-.25f},{b-1,h-.25f},.8f,light);
    if (model == Model::Compact) m.rect(a-1,h-2, b-a+3,2.5f,cream,.5f);
    const float rearPane = van ? 54 : p.back+2;
    const float rearTop = van ? 54 : a+1;
    const Color glass = rgb(0x1b3549), glint = rgb(0x57909e);
    m.panel(glass, {{rearPane,y},{rearTop,h-2},{b-1,h-2},{p.front-2,y}});
    m.panel(glint, {{rearTop+1,h-3},{b-2,h-3},{p.front-7,y+3},{rearTop+4,y+3}});
    m.panel(rgb(0x89b3b7), {{b-11,h-3},{b-7,h-3},{b+1,y+3},{b-3,y+3}});
    if (van) {
        m.rect(10,20,39,18,dark,.14f);
        m.rect(10.6f,20.6f,37.8f,16.8f,body,.10f);
        m.rect(21,23,17,11,teal,.27f);
        m.rect(23,24.5f,13,8,brass);
        m.stroke({23,32.5f},{29.5f,27},.75f,dark);
        m.stroke({29.5f,27},{36,32.5f},.75f,dark);
        m.stroke({22,32.8f},{12,32.8f},.95f,teal);
        m.stroke({21,29.5f},{15,29.5f},.95f,teal);
    } else if (!coupe && !pickup) {
        m.stroke({42,y},{38,h-2},2.4f,rubber);
        if (model == Model::Wagon) m.stroke({26,y},{23,h-2},2.4f,rubber);
    }
    m.panel(body, {{1,9},{2,y-1},{p.back,y},{p.front,y},{95,y-3},{99,y-6},
                   {99,8},{93,5},{8,5}});
    m.panel(dark, {{2,11},{98,10},{94,5},{6,5}});
    m.stroke({5,6},{96,6},2,rubber);
    m.stroke({p.back,y-.45f},{p.front,y-.45f},1,light);
    m.stroke({p.front,y-.45f},{94,y-3.15f},1,light);
    if (model == Model::Taxi) {
        m.rect(29,13,42,6,cream);
        for (int i = 0; i < 14; ++i) m.rect(29.f+3*i,13.f+i%2*3,3,3,rubber);
    } else if (van) {
        m.rect(4,16,90,2.8f,teal);
        m.rect(5,15,88,.9f,brass);
    } else if (model == Model::Wagon) {
        m.rect(29,12,43,6,rgb(0x994d35),.5f);
        m.rect(30,13,41,4,rgb(0xc58651),.5f);
    } else {
        m.stroke({28,12},{72,12},1.05f,light);
    }
    if (detailed) {
        const float rearDoor = pickup ? p.back : coupe ? 32 : van ? 53 : 42;
        m.stroke({rearDoor,7},{rearDoor,y},.33f,dark);
        m.stroke({p.front-4,7},{p.front-4,y},.33f,dark);
        if (!van && !pickup && !coupe) {
            m.stroke({27,8},{23,y},.33f,dark);
            m.rect(27,y-3.3f,5,1.4f,rubber,.65f);
            m.rect(27,y-2.8f,4.6f,.9f,chrome,.5f);
        }
        m.rect(rearDoor+3,y-3.3f,5,1.4f,rubber,.65f);
        m.rect(rearDoor+3,y-2.8f,4.6f,.9f,chrome,.5f);
        m.stroke({28,8},{72,8},.5f,chrome);
        m.stroke({p.front-8,y},{p.front-6,y+2},1.2f,rubber);
        m.rect(p.front-10,y+1,6,3,rubber,.7f);
        m.rect(p.front-9,y+2,5,2,light,.7f);
    }
    m.rect(1.2f,y-8,4.5f,6,rgb(0xac2e35),.45f);
    m.rect(1.2f,y-5.3f,4.5f,2.5f,coral,.25f);
    m.rect(92,y-8,6.4f,3.7f,cream,.37f);
    m.rect(91,y-8,2,3.7f,brass,.24f);
    m.rect(0,6,9,3,steel,.7f);
    m.rect(92,6,8,3,steel,.7f);
    m.rect(.4f,8,8,1,chrome);
    m.rect(92,8,7.4f,1,chrome);
    m.wheel(18,p.radius,detailed);
    m.wheel(82,p.radius,detailed);
}

Rect modelCard(int i) { return {56.f + 197*i, 503, 183, 121}; }

struct Status {
    int count{}, parked{}, damaged{};
    float damage{};
    const Car* driven{};
};

std::string condition(float damage) {
    const float remaining = 100*(1 - std::clamp(damage,0.f,1.f));
    return std::to_string(static_cast<int>(std::round(remaining))) + "%";
}

void meter(float y, std::string_view title, std::string_view value, float proportion, Color color,
           bool squared = false) {
    label(title,831,y,18,cream);
    label(value,squared ? 1217 : 1224,y,18,color,1);
    if (squared) label("2",1224,y-5,12,color,1);
    box({831,y+17,393,6},rule,1);
    const float width = std::clamp(proportion,0.f,1.f)*393;
    if (width > 0) box({831,y+17,width,6},color,1);
}

void details(int selected, const Status& status) {
    const CarSpec& spec = carSpecs[selected];
    label(spec.name,829,130,46,cream);
    label("0"+std::to_string(selected+1)+" / 06",1224,132,20,brass,1,2);
    label(prints[selected].note,831,177,18,muted,0,.3f,393);
    char value[96]{};
    std::snprintf(value,sizeof(value),"%.2f m  x  %.2f m",spec.length,spec.width);
    label("FACTORY SPECS",831,219,14,brass,0,2);
    label(value,1224,219,16,muted,1);
    float speed = 0, acceleration = 0, braking = 0;
    for (const auto& model : carSpecs) {
        speed = std::max(speed,model.topSpeed);
        acceleration = std::max(acceleration,model.acceleration);
        braking = std::max(braking,model.brakes);
    }
    std::snprintf(value,sizeof(value),"%.0f km/h",spec.topSpeed*3.6f);
    meter(254,"Top speed",value,spec.topSpeed/speed,mint);
    std::snprintf(value,sizeof(value),"%.1f m/s",spec.acceleration);
    meter(300,"Acceleration",value,spec.acceleration/acceleration,mint,true);
    std::snprintf(value,sizeof(value),"%.1f m/s",spec.brakes);
    meter(346,"Braking",value,spec.brakes/braking,mint,true);
    const float damage = status.count ? status.damage/static_cast<float>(status.count) : 1;
    meter(405,"Average condition",status.count ? condition(damage) : "Unavailable",
          1-damage,damage > .35f ? coral : brass);
    label(std::to_string(status.parked)+" parked",831,460,18,muted);
    if (status.driven) {
        label("Your car   "+condition(status.driven->damage),1224,460,18,brass,1);
    } else {
        label(std::to_string(status.damaged)+" damaged",1224,460,18,status.damaged ? coral : muted,1);
    }
}

void key(std::string_view text, float x, float y, float w) {
    box({x,y-12,w,27},rule,.36f);
    box({x,y-12,w,24},cream,.36f);
    label(text,x+.5f*w,y,15,ink,.5f);
}

} // namespace

int fleetHit(Vec mouse) {
    for (int i = 0; i < modelCount; ++i) {
        if (modelCard(i).contains(mouse)) return i;
    }
    return -1;
}

void drawFleet(const std::vector<Car>& cars, int selected, float seconds) {
    selected = std::clamp(selected,0,modelCount-1);
    std::array<Status,modelCount> status{};
    for (const Car& car : cars) {
        const int i = static_cast<int>(car.model);
        if (i < 0 || i >= modelCount) continue;
        ++status[i].count;
        status[i].damage += car.damage;
        if (car.damage > 0) ++status[i].damaged;
        if (car.parked) ++status[i].parked;
        else status[i].driven = &car;
    }
    DrawRectangleGradientV(0,0,1280,720,rgb(0x0b323d),ink);
    sparkle({76,52},21,brass);
    label("Shared fleet",112,50,38,cream);
    line({371,54},{504,54},1,rule);
    label(std::to_string(cars.size())+" cars shared across Safira",713,53,18,muted,.5f);
    line({918,54},{958,54},1,rule);
    label("SAFIRA DISPATCH",1224,53,18,brass,1,3.4f);
    box({53,102,737,380},rule,.044f);
    waterfront(seconds);
    const Model current = static_cast<Model>(selected);
    const float width = 526 + (carSpec(current).length-4)*59;
    illustration(current,{421,433},width,true);
    details(selected,status[selected]);

    for (int i = 0; i < modelCount; ++i) {
        const bool active = i == selected;
        const Rect r = modelCard(i);
        const Vec center = r.center();
        box(r,active ? brass : rule,.17f);
        box({r.x+2,r.y+2,r.w-4,r.h-4},active ? teal : rgb(0x103641),.15f);
        illustration(static_cast<Model>(i),{center.x,r.y+73},133,false);
        label(carSpecs[i].name,center.x,r.y+96,19,active ? brass : cream,.5f);
        if (active) sparkle({r.x+15,r.y+15},8,brass);
        if (status[i].driven) DrawCircleV({r.x+r.w-16,r.y+16},5,mint);
    }
    key("Left / Right",56,670,105);
    key("Up / Down",168,670,100);
    label("Browse",281,670,18,muted);
    key("F",405,670,28);
    label("Stand by a parked car to enter. Stop to get out.",447,670,18,cream,0,.3f,516);
    key("Esc",1031,670,49);
    label("or",1097,670,16,muted,.5f);
    key("G",1116,670,28);
    label("Back",1160,670,18,muted);
}

} // namespace safira
