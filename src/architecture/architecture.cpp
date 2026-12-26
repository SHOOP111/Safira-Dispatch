#include "safira/architecture.hpp"

#include <rlgl.h>

namespace safira {
namespace {

constexpr Color rgb(unsigned c) {
    return {static_cast<unsigned char>(c >> 16), static_cast<unsigned char>(c >> 8),
            static_cast<unsigned char>(c), 255};
}

constexpr Color limestone = rgb(0xffe7bc), chalk = rgb(0xfff7db), sandstone = rgb(0xcf976b);
constexpr Color ink = rgb(0x242a44), shade = rgb(0x40374b), cedar = rgb(0x894335);
constexpr Color jade = rgb(0x137d78), turquoise = rgb(0x28b9a9), blue = rgb(0x164766);
constexpr Color brick = rgb(0xc4513e), brass = rgb(0xeaaa42), gold = rgb(0xffdb74);
constexpr Color window = rgb(0x265465), warm = rgb(0xffc45b);

unsigned char channel(float value) {
    return static_cast<unsigned char>(std::clamp(value + .5f, 0.f, 255.f));
}
Color light(Color c, float k) {
    return {channel(c.r*k), channel(c.g*k), channel(c.b*k), c.a};
}
Color blend(Color a, Color b, float t) {
    return {channel(a.r + (b.r-a.r)*t), channel(a.g + (b.g-a.g)*t),
            channel(a.b + (b.b-a.b)*t), a.a};
}
Color faceColor(Color c, Vec n) {
    const float k = .92f - .12f*n.x - .068f*n.y;
    return {channel(c.r*k), channel(c.g*(k*.96f+.04f)), channel(c.b*(k*.72f+.28f)), c.a};
}
Color glaze(Color c, float alpha) {
    c.a = channel(alpha);
    return c;
}

// Stucco, second coat, joinery, painted trims and roof clay.
struct Paint { Color wall, accent, wood, trim, roof; };
constexpr Paint colors[] = {
    {rgb(0xe5bb8b), rgb(0xf8e3b5), rgb(0x237b86), rgb(0xfce3b7), rgb(0xb7583f)}, // Harbor
    {rgb(0xf6cb95), rgb(0xd77856), rgb(0x126e67), rgb(0xffe4ad), rgb(0xd18c5d)}, // Medina
    {rgb(0xe6d9a3), rgb(0xf4b88a), rgb(0x426e50), rgb(0xffecbe), rgb(0xd27250)}, // Gardens
    {rgb(0xc77858), rgb(0xd6af88), rgb(0x3c5362), rgb(0xffd295), rgb(0x84696b)}, // Foundry
    {rgb(0xf6d6a0), rgb(0xe8a36d), rgb(0x37516f), rgb(0xffedc4), rgb(0xd08a5a)}, // University
    {rgb(0xf7e8c8), rgb(0xe4c2a6), rgb(0x387e84), rgb(0xfff4da), rgb(0xbb634a)}, // Heights
    {rgb(0xf2b569), rgb(0xdc7651), rgb(0x815049), rgb(0xffdeb1), rgb(0xd5764c)}, // Market
    {rgb(0xf2cf9e), rgb(0xe09a68), rgb(0x1b716e), rgb(0xffe9c3), rgb(0xc57850)}, // Civic
    {rgb(0xf5dfbb), rgb(0xeda37f), rgb(0x2876a1), rgb(0xfff3d5), rgb(0xba644f)}  // Corniche
};

Paint paint(const Building& b) {
    Paint p = colors[static_cast<int>(b.district)];
    const auto n = static_cast<unsigned>(b.seed);
    p.wall = blend(p.wall, p.accent, (n%5)*.19f);
    if ((n/7)%4 == 0) p.wall = blend(p.wall, chalk, .41f);
    if ((n/11)%5 == 0) p.wood = cedar;
    if (b.site == Site::Mosque) p = {limestone, sandstone, jade, chalk, turquoise};
    if (b.site == Site::Clinic) p = {chalk, turquoise, jade, limestone, rgb(0x9acabc)};
    if (b.site == Site::Depot) p = {rgb(0xffcd83), brick, jade, limestone, brick};
    if (b.site == Site::School) p.wood = rgb(0x1c6f9a);
    return p;
}

// Local frame. x points to the right on the facade, z points out of its door.
struct Frame {
    Vec c;
    Vec x{1,0}, z{0,1};
    Vec at(float u, float v = 0.f) const { return c + x*u + z*v; }
    Frame shift(float u, float v = 0.f) const { return {at(u,v),x,z}; }
    Frame turn() const { return {c,-z,x}; }
    Frame back() const { return {c,-x,-z}; }
};

struct Lot {
    Frame f;
    float w, d;
    Frame front() const { return f.shift(0,d*.5f); }
    Lot turn() const { return {f.turn(),d,w}; }
};

Lot orient(const City& city, const Building& b) {
    const Rect r = b.box;
    Lot lot{{r.center()},r.w,r.h};
    if (b.site == Site::Count) {
        // Choose the closest side to a road for anonymous shop doors.
        const Vec s = r.center() - Vec{margin, margin};
        const Vec block{std::fmod(s.x, pitch),std::fmod(s.y, pitch)};
        const float gaps[] = {pitch-block.y-r.h*.5f, pitch-block.x-r.w*.5f,
                              block.y-r.h*.5f, block.x-r.w*.5f};
        int side = 0;
        for (int i=1; i<4; ++i) if (gaps[i] < gaps[side]) side = i;
        for (int i=0; i<side; ++i) lot = lot.turn();
    } else {
        const Vec entry = city.at(b.site).pos-r.center();
        for (int i=0; i<3 && dot(lot.f.z,entry)<std::abs(dot(lot.f.x,entry)); ++i)
            lot = lot.turn();
    }
    return lot;
}

struct Point {
    Vec p;
    float h;
};

// Common angular samples for 8, 10, 12, 16, 20, 24 and 32-sided ornaments.
// All rings in a dome therefore meet exactly, including the closing seam.
Vec radial(int index, int sides) {
    static const auto circle=[] {
        std::array<Vec,480> samples{};
        for (int i=0; i<480; ++i) samples[i]=direction(2*pi*i/480.f);
        return samples;
    }();
    if (index==sides) return {1,0};
    return 480%sides==0 ? circle[index*(480/sides)] : direction(index*2*pi/sides);
}

// Reject only parcels entirely outside a plane. The regular and orbit
// cameras both use a level horizon and the same 16:9 render texture.
struct Frustum {
    struct Plane {
        Vec normal{};
        float y{};
        bool excludes(Rect r, float height, Vec eye, float eyeHeight) const {
            const Vec corner{normal.x>0 ? r.x+r.w+2.f : r.x-2.f,
                             normal.y>0 ? r.y+r.h+2.f : r.y-2.f};
            return dot(normal,corner-eye)+y*((y>0 ? height : 0.f)-eyeHeight)<0;
        }
    };
    Plane above, below, west, east;

    explicit Frustum(const Camera3D& camera) {
        if (camera.projection!=CAMERA_PERSPECTIVE || camera.fovy<=0) return;
        const Vec axis{camera.target.x-camera.position.x,camera.target.z-camera.position.z};
        const float dz=length(axis), dy=camera.target.y-camera.position.y;
        if (dz<.001f) return;
        const float slope=std::tan(camera.fovy*pi/360.f);
        const Vec up=axis*(-dy/dz);
        above={axis*slope-up,dy*slope-dz};
        below={axis*slope+up,dy*slope+dz};
        const Vec across=right(axis)*(std::sqrt(dz*dz+dy*dy)/dz);
        const float horizontal=slope*(16.f/9.f);
        west={axis*horizontal+across,dy*horizontal};
        east={axis*horizontal-across,dy*horizontal};
    }
    bool excludes(Rect r, float height, Vec eye, float eyeHeight) const {
        return above.excludes(r,height,eye,eyeHeight) || below.excludes(r,height,eye,eyeHeight)
            || west.excludes(r,height,eye,eyeHeight) || east.excludes(r,height,eye,eyeHeight);
    }
};

// The roof gets sliced by a horizontal plane when the player walks behind
// the building. Intersections preserve the profile of eaves and sloped roofs.
class Architecture {
    const View& view;
    const Vec eye;
    float cap = 1000.f;
    bool close = true;

    static void emit(Point p) {
        rlVertex3f(p.p.x, p.h, p.p.y);
    }
    static void surface(Color col, Point a, Point b, Point c, Point d) {
        rlColor4ub(col.r,col.g,col.b,col.a);
        emit(a); emit(b); emit(c); emit(d);
    }
    void quad(Color col, Point a, Point b, Point c, Point d) const {
        if (cap > 100.f || std::max({a.h,b.h,c.h,d.h}) <= cap) {
            surface(col,a,b,c,d);
            return;
        }
        if (std::min({a.h,b.h,c.h,d.h}) >= cap) return;
        Point out[6];
        int count = 0;
        Point prev = d;
        for (Point next : {a,b,c,d}) {
            if ((prev.h < cap) != (next.h < cap)) {
                const float t = (cap-prev.h) / (next.h-prev.h);
                out[count++] = {prev.p + (next.p-prev.p)*t,cap};
            }
            if (next.h < cap) out[count++] = next;
            prev = next;
        }
        for (int i=2; i<count; ++i) surface(col,out[0],out[i-1],out[i],out[i]);
    }
    void panel(Frame f, float w, float lo, float hi, Color col) const {
        if (lo >= cap) return;
        const Vec l = f.at(-.5f*w), r = f.at(.5f*w);
        quad(col,{l,lo},{r,lo},{r,hi},{l,hi});
    }
    void top(Frame f, float w, float d, float h, Color col) const {
        if (h > cap) return;
        const float u=w*.5f, v=d*.5f;
        quad(col,{f.at(-u,v),h},{f.at(u,v),h},{f.at(u,-v),h},{f.at(-u,-v),h});
    }
    void box(Frame f, float w, float d, float lo, float hi, Color col, Color lid) const {
        if (lo >= cap) return;
        const Vec side = eye-f.c;
        const float dx=dot(side,f.x), dz=dot(side,f.z);
        if (dz > d*.5f) panel(f.shift(0,d*.5f),w,lo,hi,faceColor(col,f.z));
        if (dz < -d*.5f) panel(f.back().shift(0,d*.5f),w,lo,hi,faceColor(col,-f.z));
        if (dx > w*.5f) panel(f.turn().shift(0,w*.5f),d,lo,hi,faceColor(col,f.x));
        if (dx < -w*.5f) panel(f.turn().back().shift(0,w*.5f),d,lo,hi,faceColor(col,-f.x));
        top(f,w,d,std::min(hi,cap),hi > cap ? shade : lid);
    }
    void box(Frame f, float w, float d, float lo, float hi, Color col) const {
        box(f,w,d,lo,hi,col,light(col,1.09f));
    }
    // Moldings and contact shadows need only a narrow rim. Filling every
    // floor slab would shade the whole footprint again at every storey.
    void rim(Lot l, float extra, float lo, float hi, Color col) const {
        if (lo>=cap) return;
        const float y=std::min(hi,cap);
        const Color lid=lo==hi ? col : light(col,1.09f);
        for (int side=0; side<4; ++side,l=l.turn()) {
            const Frame edge=l.front();
            const float half=l.w*.5f;
            const Frame outside=edge.shift(0,extra);
            if (lo<hi && visible(outside))
                panel(outside,l.w+2*extra,lo,y,faceColor(col,outside.z));
            quad(lid,{outside.at(-half-extra),y},{outside.at(half+extra),y},
                     {edge.at(half),y},{edge.at(-half),y});
        }
    }
    // A regular tapered drum. The same sample points are used for the next
    // ring, so stacked domes have unbroken joints even at very low facet counts.
    void drum(Vec center, float lo, float hi, float r0, float r1, int count, Color col,
              bool lid = true, bool ribs = false) const {
        if (lo >= cap) return;
        const bool sliced = hi>cap;
        if (sliced) {
            r1 += (r0-r1)*((hi-cap)/(hi-lo));
            hi = cap;
        }
        const float tilt=std::clamp((r0-r1)/(hi-lo+.001f),-1.f,1.f);
        const Color lidColor=sliced ? shade : light(col,1.1f);
        Vec a{1,0};
        for (int i=1; i<=count; ++i) {
            const Vec b=radial(i,count);
            const Vec normal = (a+b)*.5f;
            const Vec ca=center+a*r1, cb=center+b*r1;
            Color side = light(faceColor(col,normal),1.f + .17f*tilt);
            if (ribs && (i%2)) side=light(side,.89f);
            quad(side,{center+b*r0,lo},{center+a*r0,lo},{ca,hi},{cb,hi});
            if ((lid || sliced) && r1>.001f) {
                quad(lidColor,{center,hi},{cb,hi},{ca,hi},{ca,hi});
            }
            a=b;
        }
    }
    void disk(Vec center, float radius, float h, Color c, int steps=12) const {
        if (h>cap) return;
        Vec a=center+Vec{radius,0};
        for (int i=1; i<=steps; ++i) {
            const Vec b=center+radial(i,steps)*radius;
            quad(c,{center,h},{b,h},{a,h},{a,h});
            a=b;
        }
    }
    void diamond(Frame f, float y, float w, float h, Color c) const {
        quad(c,{f.at(-w*.5f),y},{f.c,y-h*.5f},{f.at(w*.5f),y},{f.c,y+h*.5f});
    }
    void slope(Frame f, float w, float d, float low, float high, Color c) const {
        quad(c,{f.at(-.5f*w,d),low},{f.at(.5f*w,d),low},
               {f.at(.5f*w),high},{f.at(-.5f*w),high});
    }
    Color glass(unsigned key) const {
        if (key%7 == 0) return blend(window,ink,.54f);
        const Color day = key%3 ? window : rgb(0x347685);
        const Color night = key%4 ? warm : rgb(0xffe595);
        return blend(day,night,view.night);
    }
    Color lamp() const { return blend(gold,rgb(0xfff7b0),view.night); }
    bool visible(Frame f) const { return dot(f.z,eye-f.c) > 0.f; }

    void shadow(Rect r, float h) const;
    void arch(Frame f, float w, float lo, float hi, Color color, int segments=8) const;
    void door(Frame f, float w, float h, const Paint& p, bool ornate) const;
    void awning(Frame f, float span, float high, float reach, Color fabric, int panels) const;
    void opening(Frame f, float base, float span, float h, const Paint& p, unsigned seed,
                 bool arched, bool balcony) const;
    void sign(Frame f, float h, Color c, Site site) const;
    void frontage(Lot l, const Building& b, const Paint& p, float height) const;
    void terrace(Lot l, float h, const Paint& p, bool teeth) const;
    void tileRoof(Lot l, float h, float rise, Color color) const;
    void roof(Lot l, const Building& b, const Paint& p) const;
    void greenhouse(Lot l, float h, float rise, Color edge, int aisles) const;
    void tank(Frame f, float h, float r, Color col) const;
    void dome(Vec center, float h, float r, Color enamel, bool royal) const;
    void minaret(Vec center, float base) const;
    void mosque(Lot l, const Building& b, const Paint& p) const;
    void landmark(Lot l, const Building& b, const Paint& p) const;
    void lighthouse(Lot l, float h, const Paint& p) const;
    void stadium(Lot l, float h, const Paint& p) const;
    float cutHeight(Rect r) const;
    void section(Lot l, const Building& b, const Paint& p, float y) const;

public:
    explicit Architecture(const View& v) : view(v), eye{v.camera.position.x,v.camera.position.z} {}
    void city(const City& city);
};

void Architecture::shadow(Rect r, float h) const {
    const Vec sw{r.x,r.y+r.h}, se{r.x+r.w,r.y+r.h}, ne{r.x+r.w,r.y};
    const Vec cast=Vec{.48f,.32f}*h;
    const Color penumbra=glaze(rgb(0x2b233f),65.f*(1.f-.54f*view.night-.22f*view.wet));
    // Street paint is drawn without depth writes, tire tracks are at .043.
    constexpr float y=.026f;
    quad(penumbra,{sw,y},{sw+cast,y},{se+cast,y},{se,y});
    quad(penumbra,{se,y},{se+cast,y},{ne+cast,y},{ne,y});
    const Lot l{{r.center()},r.w,r.h};
    rim(l,.41f,.031f,.031f,glaze(ink,47.f));
    rim(l,.18f,.036f,.036f,glaze(ink,72.f));
}

void Architecture::arch(Frame f, float w, float lo, float hi, Color col, int segments) const {
    if (cap <= lo) return;
    const float rise=std::min(.62f*w,(hi-lo)*.60f);
    const float base=hi-rise;
    panel(f,w,lo,base,col);
    if (cap <= base) return;
    if (!close) segments=std::min(segments,4);
    Point a{f.at(-w*.5f),base};
    for (int i=1; i<=segments; ++i) {
        const float t = 2.f*i/segments-1.f;
        const float curve = std::sqrt(std::max(0.f,1.f-t*t))*(1.f-.18f*std::abs(t));
        const Point b{f.at(t*w*.5f),base+rise*curve};
        quad(col,{f.c,base},b,a,a);
        a=b;
    }
}

void Architecture::door(Frame f, float w, float h, const Paint& p, bool ornate) const {
    const Color wood=light(p.wood,.77f);
    arch(f.shift(0,.038f),w+.65f,0,h+.38f,p.trim);
    arch(f.shift(0,.07f),w+.32f,0,h+.18f,shade);
    arch(f.shift(0,.10f),w,0,h,wood);
    const float transom=h*.64f;
    panel(f.shift(0,.13f),w,.08f,transom,ink);
    for (float side : {-1.f,1.f}) {
        const Frame leaf = f.shift(side*w*.24f,.155f);
        panel(leaf,w*.445f,.15f,transom-.06f,wood);
        panel(leaf.shift(0,.03f),w*.32f,.35f,transom-.27f,p.wood);
        diamond(leaf.shift(-side*w*.15f,.055f),transom*.49f,.14f,.23f,brass);
        if (ornate) {
            diamond(leaf.shift(0,.08f),transom*.59f,w*.26f,transom*.46f,light(wood,.73f));
            diamond(leaf.shift(0,.10f),transom*.59f,w*.14f,transom*.26f,brass);
        }
        const Frame pilaster=f.shift(side*(w*.5f+.17f),.105f);
        box(pilaster,.22f,.24f,.1f,transom+.1f,p.trim);
        box(pilaster,.37f,.34f,transom-.05f,transom+.14f,brass);
        const Frame lightFrame = f.shift(side*(w*.5f+.60f),.16f);
        box(lightFrame,.27f,.34f,transom-.44f,transom, lamp());
        box(lightFrame,.39f,.43f,transom,transom+.14f,wood);
        box(lightFrame,.35f,.39f,transom-.54f,transom-.44f,wood);
        if (view.night>.03f) {
            const Vec center=lightFrame.at(0,.45f);
            disk(center,1.45f,.059f,glaze(brass,view.night*45));
            disk(center,.9f,.064f,glaze(warm,view.night*69));
        }
    }
    diamond(f.shift(0,.14f),h*.805f,w*.29f,h*.22f,lamp());
    box(f.shift(0,.32f),w+.62f,.66f,.04f,.13f,light(p.trim,.85f));
}

void Architecture::awning(Frame f, float span, float high, float reach, Color fabric, int panels) const {
    const float low = high - reach*.43f;
    if (low-.3f>cap) return;
    const float w=span/panels;
    if (visible(f)) panel(f.shift(0,.032f),span,low-.46f,high,light(fabric,.43f));
    for (int i=0; i<panels; ++i) {
        Frame strip=f.shift(w*(i+.5f)-span*.5f);
        const Color c = i%2 ? limestone : fabric;
        slope(strip,w,reach,low,high,c);
        const Frame lip=strip.shift(0,reach);
        const auto hem=light(c,.78f);
        panel(lip,w,low-.19f,low,hem);
        quad(hem,{lip.at(-.5f*w),low-.19f},{lip.at(-.31f*w),low-.29f},
                 {lip.at(.31f*w),low-.29f},{lip.at(.5f*w),low-.19f});
    }
    for (float s : {-1.f,1.f}) {
        const Frame end=f.shift(s*(span*.5f-.09f),reach*.94f);
        box(end,.13f,.13f,low-.41f,low+.08f,cedar);
        box(end,.19f,.2f,low-.41f,low-.31f,brass);
    }
}

void Architecture::opening(Frame f, float base, float span, float h, const Paint& p,
                           unsigned seed, bool arched, bool balcony) const {
    if (base>=cap || h<.5f) return;
    const float w=std::min(span*.49f,h*.81f);
    const float hi=base+h;
    if (arched) {
        arch(f.shift(0,.037f),w+.22f,base,hi+.15f,p.trim,6);
        arch(f.shift(0,.067f),w,base+.08f,hi,shade,6);
    } else {
        panel(f.shift(0,.037f),w+.24f,base,hi+.11f,light(p.trim,.97f));
        panel(f.shift(0,.067f),w,base+.08f,hi,ink);
    }
    const float paneTop = arched ? hi-h*.24f : hi-.1f;
    panel(f.shift(0,.09f),w*.82f,base+.18f,paneTop,glass(seed));
    if (!close) return;
    panel(f.shift(0,.12f),w*.06f,base+.18f,paneTop,p.wood);
    if (arched) diamond(f.shift(0,.122f),hi-h*.15f,w*.19f,h*.2f,brass);
    if (!arched && (seed%4!=0)) {
        for (float s : {-1.f,1.f}) {
            panel(f.shift(w*s*.66f,.085f),w*.24f,base+.1f,hi,p.wood);
            panel(f.shift(w*s*.66f,.107f),w*.15f,base+h*.21f,hi-h*.2f,light(p.wood,.77f));
        }
    }
    if (!balcony) {
        box(f.shift(0,.14f),w+.42f,.31f,base-.10f,base+.04f,p.trim);
        return;
    }
    const float width=std::min(span*.91f,w+.85f);
    box(f.shift(0,.36f),width,.76f,base-.22f,base,light(p.trim,.92f));
    box(f.shift(0,.68f),width,.14f,base+.59f,base+.69f,p.wood);
    for (int i=0; i<6; ++i) {
        const float offset=width*(i*.18f-.45f);
        panel(f.shift(offset,.69f),.069f,base,base+.61f,p.wood);
    }
    if (seed%2==0) {
        box(f.shift(width*.23f,.68f),width*.38f,.29f,base+.43f,base+.69f,brick);
        box(f.shift(width*.23f,.69f),width*.44f,.35f,base+.70f,base+.90f,rgb(0x438354));
    }
}

// Pictographs are readable from the road in either direction.
void Architecture::sign(Frame f, float h, Color c, Site site) const {
    box(f,.14f,1.28f,h+.45f,h+.56f,cedar);
    const Frame center = f.shift(0,.88f);
    box(center,.2f,1.16f,h-.56f,h+.46f,brass);
    for (const Frame side : {center.turn(),center.turn().back()}) {
        const Frame face=side.shift(0,.13f);
        if (!visible(face)) continue;
        panel(face,1.04f,h-.49f,h+.39f,c);
        Frame icon=face.shift(0,.033f);
        if (site==Site::Clinic) {
            panel(icon,.65f,h-.16f,h+.04f,chalk);
            panel(icon,.2f,h-.38f,h+.26f,chalk);
        } else if (site==Site::Bakery || site==Site::TeaHouse) {
            arch(icon,.69f,h-.21f,h+.19f,gold,6);
            panel(icon,.76f,h-.29f,h-.24f,limestone);
        } else if (site==Site::Depot || site==Site::Printshop) {
            panel(icon,.68f,h-.29f,h+.21f,limestone);
            diamond(icon.shift(0,.032f),h+.1f,.68f,.4f,brass);
        } else {
            diamond(icon,h-.05f,.81f,.72f,limestone);
            diamond(icon.shift(0,.033f),h-.05f,.44f,.39f,brass);
        }
    }
}

void Architecture::frontage(Lot l, const Building& b, const Paint& p, float h) const {
    const bool retail=b.kind==BuildingKind::Shop || b.site==Site::Souk || b.site==Site::Orchard ||
        b.site==Site::TeaHouse || b.site==Site::Bakery || b.site==Site::Printshop;
    const bool mill=b.kind==BuildingKind::Factory || b.kind==BuildingKind::Warehouse ||
        b.site==Site::Workshop || b.site==Site::Warehouse || b.site==Site::Pier;
    const bool modern=b.kind==BuildingKind::Office || b.kind==BuildingKind::Tower;
    const bool publicBuilding=b.site!=Site::Count || b.kind==BuildingKind::Hall;
    const unsigned key=static_cast<unsigned>(b.seed);
    const bool arcades=b.district==District::Medina || b.district==District::Civic ||
                       b.district==District::Market || publicBuilding;
    const int levels = mill ? 1 : std::max(1,static_cast<int>(h/3.42f+.3f));
    const float storey=h/levels;
    constexpr Color textiles[] = {jade, brick, rgb(0xf09939), rgb(0x3871a0), rgb(0xb5354e)};
    const Color textile = b.site==Site::TeaHouse ? jade : textiles[(key/19)%5];

    box(l.f,l.w,l.d,0,h,p.wall,p.roof);
    rim(l,.085f,0,.49f,light(p.accent,.74f));
    rim(l,.10f,.49f,.62f,p.trim);
    for (int level=1; level<levels; ++level) {
        const float y=level*storey;
        if (cap <= y-.26f) break;
        rim(l,.16f,y-.27f,y-.13f,light(p.wood,.82f));
        rim(l,.225f,y-.13f,y+.04f,p.trim);
    }
    rim(l,.15f,h-.41f,h-.22f,p.wood);
    rim(l,.255f,h-.22f,h+.02f,p.trim);

    for (int side=0; side<4; ++side,l=l.turn()) {
        const Frame a=l.front();
        const bool entrance=side==0;
        if (!visible(a)) continue;
        const int bays=std::max(3,static_cast<int>((l.w-.9f)/(mill?4.5f:3.45f)) | 1);
        const float step=(l.w-.75f)/bays;
        for (float s : {-1.f,1.f}) {
            const Frame post = a.shift((l.w*.5f-.3f)*s,.06f);
            box(post,.36f,.23f,.56f,h-.31f,light(p.trim,.96f));
            if (close && !modern) {
                for (float y=.78f; y<h-.84f && y<cap; y+=1.16f)
                    box(post.shift(0,.04f),.55f,.24f,y,y+.27f,p.trim);
            }
        }
        if (entrance) {
            const float doorHeight = std::min(publicBuilding ? 3.42f : 2.89f,storey-.46f);
            door(a,std::min(step*.66f,publicBuilding ? 2.35f : 1.85f),doorHeight,p,publicBuilding);
            if (retail || publicBuilding) sign(a.shift(step*.53f),doorHeight-.28f,p.wood,b.site);
        }
        for (int bay=0; bay<bays; ++bay) {
            const float u=(bay-bays/2)*step;
            const Frame f=a.shift(u);
            if (mill) {
                if (entrance && bay==bays/2) continue;
                const float y=std::min(4.72f,h*.69f);
                panel(f.shift(0,.04f),step*.87f,.08f,y+.18f,shade);
                panel(f.shift(0,.068f),step*.76f,.12f,y,p.wood);
                if (close) for (float z=.35f; z<y; z+=.34f)
                    panel(f.shift(0,.097f),step*.75f,z,z+.053f,light(p.wood,.68f));
                panel(f.shift(0,.055f),step*.83f,y+.41f,h-.66f,glass(key+bay));
                box(f.shift(0,.19f),step*.94f,.46f,y+.08f,y+.26f,p.trim);
                continue;
            }
            for (int level=0; level<levels; ++level) {
                const float y=level*storey;
                if (cap<=y+.38f) break;
                if (entrance && level==0 && bay==bays/2) continue;
                const unsigned variant = key+37*level+13*bay+side*11;
                if (level==0 && retail) {
                    panel(f.shift(0,.05f),step*.89f,.47f,storey-.43f,p.wood);
                    panel(f.shift(0,.084f),step*.78f,.68f,storey-.63f,glass(variant));
                    panel(f.shift(0,.109f),.12f,.68f,storey-.63f,p.wood);
                    box(f.shift(0,.22f),step*.91f,.54f,.48f,.74f,p.trim);
                    if (b.site==Site::Souk || b.site==Site::Orchard || variant%3==0) {
                        for (int i=0; i<4; ++i) {
                            const Frame goods=f.shift((i-1.5f)*step*.18f,.32f);
                            box(goods,step*.155f,.25f,.74f,.93f+(i%2)*.11f,textiles[(i+bay)%5]);
                        }
                    }
                } else if (modern) {
                    panel(f.shift(0,.04f),step*.94f,y+.59f,y+storey-.51f,ink);
                    panel(f.shift(0,.073f),step*.87f,y+.74f,y+storey-.64f,glass(variant));
                    panel(f.shift(0,.093f),.12f,y+.74f,y+storey-.64f,p.wood);
                    box(f.shift(0,.13f),step,.29f,y+.47f,y+.57f,p.trim);
                } else {
                    const bool balcony = level>0 && variant%3==0 && !publicBuilding;
                    const float sill = balcony ? .42f : .85f;
                    opening(f,y+sill,step,std::min(2.61f,storey-sill-.57f),p,variant,
                            arcades || (key/79)%3==0,balcony);
                }
            }
        }
        if (retail || (entrance && b.site==Site::Depot)) {
            const int sections = b.site==Site::Souk ? 3 : 1;
            const float sectionWidth = (l.w-1.f)/sections;
            for (int n=0; n<sections; ++n) {
                const Color fabric = sections==1 ? textile : textiles[(n+key)%5];
                awning(a.shift(sectionWidth*(n-(sections-1)*.5f)),sectionWidth-.11f,
                       storey-.03f,entrance ? 1.41f : 1.07f,fabric,
                       std::max(5,static_cast<int>(sectionWidth/.88f)|1));
            }
        } else if (entrance && publicBuilding && !mill) {
            const float span = std::min(6.3f,l.w*.59f);
            const float y = std::min(storey-.14f,3.94f);
            box(a.shift(0,.56f),span,1.25f,y-.1f,y+.13f,p.wood);
            box(a.shift(0,.56f),span+.25f,1.45f,y+.13f,y+.28f,p.trim);
            for (float s : {-1.f,1.f}) {
                Frame post=a.shift(s*(span*.5f-.36f),.84f);
                box(post,.29f,.29f,.08f,y,p.trim);
                box(post,.48f,.48f,.07f,.48f,p.accent);
                box(post,.46f,.46f,y-.35f,y-.10f,brass);
            }
        }
    }
}

void Architecture::terrace(Lot l, float h, const Paint& p, bool teeth) const {
    if (cap<h) return;
    box(l.f,l.w+.30f,l.d+.30f,h,h+.12f,p.trim,light(p.accent,.68f));
    top(l.f,l.w-1.35f,l.d-1.35f,h+.15f,blend(p.roof,p.trim,.42f));
    top(l.f.shift(.19f,.16f),l.w-1.78f,l.d-1.78f,h+.18f,blend(p.roof,p.trim,.63f));
    for (int side=0; side<4; ++side,l=l.turn()) {
        const Frame edge = l.front().shift(0,-.17f);
        box(edge,l.w,.37f,h+.10f,h+.55f,p.wall,p.trim);
        box(edge,l.w+.08f,.46f,h+.55f,h+.67f,p.trim);
        if (teeth) {
            const int n=std::max(2,static_cast<int>(l.w/1.75f));
            for (int i=0; i<n; ++i)
                box(edge.shift(l.w*((i+.5f)/n-.5f)),.66f,.43f,h+.67f,h+.99f,p.trim);
        } else {
            box(edge.shift(l.w*.5f-.22f),.57f,.57f,h+.52f,h+.87f,p.trim);
        }
    }
}

void Architecture::tileRoof(Lot l, float h, float rise, Color color) const {
    if (cap<=h) return;
    const float inset=std::min(l.w,l.d)*.47f;
    const float ridge=h+rise;
    box(l.f,l.w+.72f,l.d+.72f,h,h+.16f,cedar);
    for (int side=0; side<4; ++side,l=l.turn()) {
        const float half=l.w*.5f+.36f;
        const float depth=l.d*.5f+.36f;
        const int sections=std::max(3,static_cast<int>(inset/.61f));
        const Color face=faceColor(color,l.f.z);
        for (int i=0; i<sections; ++i) {
            const float a=i*inset/sections, b=(i+1)*inset/sections;
            const float y=h+.16f+(ridge-h-.16f)*a/inset;
            const float z=h+.16f+(ridge-h-.16f)*b/inset;
            const auto left=[&](float in) { return l.f.at(-half+in,depth-in); };
            const auto rightEdge=[&](float in) { return l.f.at(half-in,depth-in); };
            quad(light(face,i%2 ? 1.07f : 1.f),{left(a),y},{rightEdge(a),y},{rightEdge(b),z},{left(b),z});
            if (close) {
                const float seam=.074f;
                quad(light(face,.77f),{left(a),y+.028f},{rightEdge(a),y+.028f},
                     {rightEdge(a+seam),y+.028f+(z-y)*.14f},{left(a+seam),y+.028f+(z-y)*.14f});
            }
        }
        const Vec a=l.f.at(-half,depth), b=l.f.at(-half+inset,depth-inset);
        const Vec u=(l.f.x+l.f.z)*.10f;
        quad(light(color,1.24f),{a-u,h+.21f},{a+u,h+.21f},{b+u,ridge+.05f},{b-u,ridge+.05f});
    }
    box(l.f,l.w+.72f-inset*2,l.d+.72f-inset*2,ridge-.08f,ridge+.12f,light(color,1.17f));
}

void Architecture::greenhouse(Lot l, float h, float rise, Color edge, int aisles) const {
    const float width=l.w/aisles;
    const int bays=std::max(2,static_cast<int>(l.d/2.43f));
    const float bay=l.d/bays;
    box(l.f,l.w,l.d,h,h+.22f,edge);
    for (int a=0; a<aisles; ++a) {
        const Frame ridge=l.f.shift((a+.5f)*width-l.w*.5f);
        for (int i=0; i<bays; ++i) {
            const Frame f=ridge.shift(0,(i+.5f)*bay-l.d*.5f).turn();
            const Color sky = blend(rgb(0x569598),rgb(0xd6f4d9),.18f*(i%3));
            for (Frame side : {f,f.back()}) {
                const Color c=blend(faceColor(sky,side.z),warm,view.night*.54f);
                slope(side,bay,width*.5f,h+.22f,h+rise,c);
                slope(side.shift(bay*.5f),.14f,width*.5f,h+.27f,h+rise+.05f,edge);
            }
        }
        for (Frame gable : {ridge,ridge.back()}) {
            const Frame end=gable.shift(0,l.d*.5f);
            quad(edge,{end.at(-width*.5f),h+.22f},{end.at(width*.5f),h+.22f},
                 {end.c,h+rise},{end.c,h+rise});
        }
        box(ridge,.22f,l.d+.14f,h+rise-.1f,h+rise+.12f,edge);
    }
}

void Architecture::tank(Frame f, float h, float r, Color col) const {
    disk(f.at(r*.56f,r*.42f),r*1.3f,h+.035f,glaze(ink,75));
    drum(f.c,h,h+.36f,r*1.07f,r,10,shade);
    drum(f.c,h+.36f,h+1.78f*r,r,r,10,col);
    drum(f.c,h+r*.86f,h+r*.99f,r*1.04f,r*1.04f,10,light(col,.63f));
    drum(f.c,h+1.78f*r,h+2.1f*r,r*1.07f,r*.36f,10,light(col,.81f));
    drum(f.c,h+2.1f*r,h+2.23f*r,r*.30f,r*.30f,10,shade);
}

// The glazed dome is a set of joined latitude bands. Repeating ribs trace
// the meridians while a small gold rosette gathers them under the finial.
void Architecture::dome(Vec center, float h, float r, Color enamel, bool royal) const {
    if (cap <= h) return;
    const int facets = royal ? 32 : 16;
    const Color dark=blend(enamel,blue,.54f);
    drum(center,h,h+.09f*r,r*1.1f,r*1.08f,facets,dark);
    drum(center,h+.09f*r,h+.125f*r,r*1.072f,r*1.066f,facets,brass);
    constexpr float radial[]={1.f,1.012f,.974f,.883f,.74f,.56f,.335f,.14f,.025f};
    constexpr float rise[]={.124f,.24f,.41f,.573f,.733f,.858f,.947f,1.023f,1.087f};
    for (int i=0; i<8; ++i) {
        Color col=blend(dark,enamel,std::min(1.f,i*.51f));
        if (i==7) col=brass;
        drum(center,h+rise[i]*r,h+rise[i+1]*r,radial[i]*r,radial[i+1]*r,
             facets,col,false,true);
    }
    if (royal) {
        const float step=2*pi/16.f;
        for (int j=0; j<16; ++j) {
            const Vec a=direction(j*step), axis=right(a);
            for (int i=1; i<7; ++i) {
                const float width=i==6 ? .058f : .042f;
                const Vec b=center+a*(radial[i]*r+.022f);
                const Vec c=center+a*(radial[i+1]*r+.022f);
                const float y=h+rise[i]*r+.03f, z=h+rise[i+1]*r+.03f;
                const auto color=j%2 ? light(enamel,1.29f) : rgb(0xd5ab52);
                quad(color,{b-axis*width,y},{b+axis*width,y},{c+axis*width,z},{c-axis*width,z});
            }
            const Vec b=direction((j+.5f)*step);
            const Vec crown=center+b*(radial[6]*r+.04f);
            const float y=h+rise[6]*r+.051f;
            quad(light(brass,j%2 ? .92f : 1.15f),
                 {crown-right(b)*.23f,y},
                 {center+b*(radial[5]*r+.04f),h+rise[5]*r+.04f},
                 {crown+right(b)*.23f,y},
                 {center+b*(radial[7]*r+.04f),h+rise[7]*r+.04f});
        }
    }
    const float peak=h+r*1.083f;
    drum(center,peak-.07f,peak+.18f*r,.065f*r,.013f*r,8,gold);
    drum(center,peak+.077f*r,peak+.132f*r,.068f*r,.051f*r,8,brass);
    if (royal) {
        const Frame f{center};
        const float y=peak+r*.247f;
        // Two offset arcs form the brass crescent above the central dome.
        for (int i=0; i<14; ++i) {
            const auto rim=[&](int k, bool inner) {
                const float t=k/14.f;
                const float angle=pi*(.295f+1.41f*t);
                const float radius=(.113f-(inner ? std::sin(pi*t)*.046f : 0.f))*r;
                return Point{f.at(std::cos(angle)*radius),y+std::sin(angle)*radius};
            };
            quad(gold,rim(i,false),rim(i+1,false),rim(i+1,true),rim(i,true));
        }
    }
}

void Architecture::minaret(Vec center, float base) const {
    const Frame f{center};
    if (cap<=base) return;
    box(f,3.38f,3.38f,base,base+1.17f,limestone);
    drum(center,base+1.17f,base+1.44f,1.82f,1.53f,8,jade);
    drum(center,base+1.44f,base+7.81f,1.44f,1.22f,12,limestone);
    drum(center,base+2.02f,base+2.26f,1.48f,1.45f,12,brass);
    drum(center,base+2.27f,base+2.54f,1.44f,1.44f,12,jade);
    for (int i=0; i<12; ++i) {
        const Vec n=direction((i+.5f)*pi/6.f);
        Frame wall{center+n*1.34f,-right(n),n};
        if (!visible(wall)) continue;
        arch(wall,.46f,base+3.22f,base+6.98f,light(sandstone,.84f),4);
        arch(wall.shift(0,.033f),.27f,base+3.35f,base+6.81f,shade,4);
    }
    drum(center,base+7.39f,base+7.73f,1.27f,1.56f,12,jade);
    drum(center,base+7.73f,base+8.26f,1.56f,1.98f,12,sandstone);
    drum(center,base+8.26f,base+8.52f,2.05f,2.05f,12,limestone);
    drum(center,base+8.52f,base+8.68f,2.05f,2.05f,12,brass);
    drum(center,base+8.68f,base+11.43f,.94f,.88f,12,chalk);
    for (int i=0; i<12; ++i) {
        const Vec n=direction(i*pi/6.f);
        box({center+n*1.79f},.20f,.20f,base+8.67f,base+9.37f,limestone);
        Frame lantern{center+n*.939f,-right(n),n};
        if (visible(lantern)) arch(lantern,.34f,base+9.43f,base+11.06f,lamp(),4);
        const Vec a=center+n*1.8f, b=center+direction((i+1)*pi/6.f)*1.8f;
        quad(jade,{a,base+9.19f},{b,base+9.19f},{b,base+9.39f},{a,base+9.39f});
    }
    drum(center,base+11.43f,base+11.78f,1.04f,1.31f,12,brass);
    drum(center,base+11.78f,base+12.09f,1.31f,1.02f,12,jade);
    drum(center,base+12.09f,base+14.76f,1.02f,.095f,12,jade,false,true);
    drum(center,base+14.76f,base+15.77f,.21f,.018f,8,gold);
}

void Architecture::mosque(Lot l, const Building& b, const Paint& p) const {
    const Frame f=l.f;
    const float h=b.height;
    const float aisle=h*.67f;
    box(f,l.w,l.d,0,aisle,limestone);
    rim(l,.18f,0,.49f,light(sandstone,.8f));
    rim(l,.12f,.49f,.81f,jade);
    rim(l,.13f,aisle-.88f,aisle-.39f,blue);
    rim(l,.26f,aisle-.4f,aisle-.12f,turquoise);
    rim(l,.395f,aisle-.12f,aisle,chalk);
    terrace(l,aisle,p,true);

    for (int side=0; side<4; ++side,l=l.turn()) {
        const Frame edge = l.front();
        if (!visible(edge)) continue;
        const float bay=(l.w-1.f)/9;
        for (int i=-4; i<=4; ++i) {
            const Frame post=edge.shift((i+.5f)*bay,.06f);
            if (side==0 && std::abs(i)<2) continue;
            const Frame a=edge.shift(i*bay);
            arch(a.shift(0,.062f),bay*.96f,.86f,aisle-1.29f,sandstone);
            arch(a.shift(0,.10f),bay*.83f,.88f,aisle-1.47f,chalk);
            arch(a.shift(0,.138f),bay*.74f,.90f,aisle-1.62f,jade);
            arch(a.shift(0,.17f),bay*.61f,.98f,aisle-1.86f,blue);
            arch(a.shift(0,.199f),bay*.45f,1.17f,aisle-2.26f,glass(31+i*3));
            for (float s : {-1.f,1.f}) {
                panel(a.shift(s*.092f*bay,.22f),.105f,1.12f,aisle-2.65f,brass);
                diamond(a.shift(.32f*bay*s,.24f),aisle-1.86f,.43f,.57f,turquoise);
            }
            diamond(a.shift(0,.18f),aisle-.649f,.82f,.39f,gold);
            box(post,.32f,.54f,.53f,aisle-1.18f,chalk);
            box(post,.56f,.63f,aisle-1.96f,aisle-1.70f,brass);
            box(post,.51f,.66f,.51f,1.36f,sandstone);
        }
    }

    // Projecting portal with a tiled field, recessed pointed arch and stars.
    const float portal=h-.28f;
    const Frame porch = l.front().shift(0,.37f);
    box(porch,9.64f,1.28f,0,portal,limestone);
    box(porch,9.96f,1.52f,portal-.4f,portal,jade);
    box(porch,10.24f,1.71f,portal,portal+.24f,chalk);
    const Frame gate=porch.shift(0,.68f);
    panel(gate,8.76f,.42f,portal-.82f,blue);
    panel(gate.shift(0,.05f),8.28f,.6f,portal-1.08f,turquoise);
    panel(gate.shift(0,.084f),7.91f,.68f,portal-1.33f,jade);
    if (visible(gate)) {
        for (int i=-5; i<=5; ++i) {
            for (int j=0; j<12; ++j) {
                const Frame tile=gate.shift(i*.722f,.111f);
                const float y=1.09f+j*.745f;
                if (std::abs(i)<4 && j<8) continue;
                diamond(tile,y,.62f,.62f,((j+i)&1) ? blue : turquoise);
                if (j%2==0) diamond(tile.shift(0,.025f),y,.24f,.24f,gold);
            }
        }
        arch(gate.shift(0,.16f),6.86f,.07f,portal-1.62f,chalk,12);
        arch(gate.shift(0,.195f),6.42f,.07f,portal-1.85f,brass,12);
        arch(gate.shift(0,.228f),6.12f,.07f,portal-2.f,blue,12);
        arch(gate.shift(0,.268f),5.42f,.11f,portal-2.34f,ink,12);
        door(gate.shift(0,.29f),3.37f,5.48f,p,true);
        const Frame star=gate.shift(0,.33f);
        panel(star,1.20f,6.54f,7.74f,brass);
        diamond(star.shift(0,.03f),7.14f,1.72f,1.72f,brass);
        diamond(star.shift(0,.07f),7.14f,1.08f,1.08f,turquoise);
        diamond(star.shift(0,.10f),7.14f,.51f,.51f,gold);
    }
    for (int i=-5; i<=5; ++i) {
        const Frame crenel=gate.shift(i*.87f,-.7f);
        box(crenel,.52f,.74f,portal+.24f,portal+.55f,limestone);
        box(crenel,.32f,.49f,portal+.55f,portal+.73f,limestone);
    }

    // The prayer hall's lantern rises above the lower arcaded galleries.
    const Frame hall=f.shift(0,-1.38f);
    const float r=7.56f;
    disk(hall.at(2.12f,1.41f),10.56f,aisle+.201f,glaze(ink,64),24);
    drum(hall.c,aisle,h-.42f,10.64f,10.64f,8,limestone);
    drum(hall.c,h-.56f,h-.25f,10.72f,10.88f,8,jade);
    drum(hall.c,h-.25f,h,10.88f,11.f,8,chalk);
    for (int i=0; i<8; ++i) {
        const Vec normal = direction((i+.5f)*pi/4.f);
        const Frame face{hall.c+normal*9.86f,-right(normal),normal};
        if (!visible(face)) continue;
        for (int j=-2; j<=2; ++j) {
            const auto niche=face.shift(j*1.48f);
            arch(niche,1.01f,aisle+.42f,h-.83f,blue,6);
            arch(niche.shift(0,.044f),.74f,aisle+.53f,h-1.02f,glass(19+i*5+j),6);
        }
    }
    disk(hall.at(1.07f,.74f),8.82f,h+.019f,glaze(ink,83),32);
    drum(hall.c,h,h+.33f,r+1.16f,r+1.f,24,sandstone);
    drum(hall.c,h+.33f,h+.8f,r+.84f,r+.64f,24,blue);
    drum(hall.c,h+.8f,h+.95f,r+.74f,r+.74f,24,brass);
    dome(hall.c,h+.95f,r,jade,true);
    for (float s : {-1.f,1.f}) {
        const Vec tower=f.at(s*(l.w*.5f-2.34f),l.d*.5f-2.37f);
        disk(tower+Vec{1.64f,1.14f},2.17f,aisle+.21f,glaze(ink,75));
        minaret(tower,aisle+.13f);
        for (float z : {-1.f,1.f}) {
            const Vec cupola = f.at(s*(z>0 ? 7.62f : 11.58f),z*(l.d*.5f-3.49f));
            disk(cupola+Vec{.81f,.58f},3.15f,aisle+.223f,glaze(ink,66));
            drum(cupola,aisle+.18f,aisle+.72f,2.82f,2.73f,16,blue);
            dome(cupola,aisle+.72f,2.49f,turquoise,false);
        }
    }
}

void Architecture::roof(Lot l, const Building& b, const Paint& p) const {
    const float h=b.height;
    if (cap<=h) return;
    const unsigned key=static_cast<unsigned>(b.seed);
    const bool factory=b.kind==BuildingKind::Factory;
    if (factory || b.kind==BuildingKind::Warehouse || b.site==Site::Pier) {
        const int aisles=std::max(1,static_cast<int>(l.w/6.6f));
        greenhouse(l,h,1.61f,p.wood,aisles);
        if (factory) {
            for (float side : {-1.f,1.f}) {
                const Vec stack=l.f.at(side*l.w*.33f,-l.d*.32f);
                const float height=h+4.f+side*.54f;
                drum(stack,h,height,1.12f,.73f,10,brick);
                drum(stack,height-1.23f,height-.72f,.88f,.84f,10,p.trim);
                drum(stack,height,height+.3f,.86f,.86f,10,shade);
                disk(stack,.59f,height+.33f,ink);
            }
        }
        return;
    }
    const bool oldTown=b.district==District::Medina || b.district==District::Market;
    const bool villa=b.kind==BuildingKind::Villa;
    if (villa || (!oldTown && (b.kind==BuildingKind::House || b.kind==BuildingKind::Hall) && key%3)) {
        tileRoof(l,h,std::min(3.65f,std::min(l.w,l.d)*.23f),p.roof);
        if (key%4!=1) {
            const Frame vent=l.f.shift(l.w*.31f,-l.d*.30f);
            const float y=h+2.57f;
            box(vent,1.18f,1.31f,h,y,p.accent);
            box(vent,1.39f,1.51f,y,y+.31f,p.trim,shade);
            top(vent,.81f,.92f,y+.34f,ink);
        }
        return;
    }
    terrace(l,h,p,oldTown && key%3==1);
    const bool office=b.kind==BuildingKind::Office || b.kind==BuildingKind::Tower;
    const Frame hut=l.f.shift(-l.w*.21f,-l.d*.21f);
    const float w=l.w*.34f, d=l.d*.33f;
    const float height=h+(office ? 2.74f : 2.04f);
    top(hut.shift(.66f,.45f),w+.81f,d+.73f,h+.21f,glaze(ink,72));
    box(hut,w,d,h+.13f,height,p.wall);
    box(hut,w+.25f,d+.26f,height,height+.23f,p.trim);
    if (visible(hut)) panel(hut.shift(0,d*.5f+.04f),1.12f,h+.24f,height-.15f,p.wood);
    if (office) {
        for (int i=-1; i<=1; ++i) {
            const Frame vent=l.f.shift(l.w*.29f,i*l.d*.233f);
            const float size=std::min(2.49f,l.d*.18f);
            top(vent.shift(.31f,.28f),size+.34f,size+.33f,h+.205f,glaze(ink,63));
            box(vent,size,size,h+.18f,h+1.12f,light(p.wood,1.32f));
            disk(vent.c,size*.38f,h+1.14f,shade);
            for (float n : {-1.f,0.f,1.f})
                top(vent.shift(n*size*.19f),.123f,size*.79f,h+1.18f,p.wood);
        }
        if (b.kind==BuildingKind::Tower) {
            const Frame mast=l.f.shift(.52f,.13f);
            box(mast,.32f,.32f,h+.16f,h+4.91f,blue);
            box(mast,.46f,.46f,h+4.91f,h+5.32f,blend(brick,warm,.5f+.5f*std::sin(view.realSeconds*4)));
        }
    } else {
        tank(l.f.shift(l.w*.26f,-l.d*.27f),h+.18f,1.13f,key%3 ? p.wood : brick);
        if (close && key%2) {
            const Frame rug=l.f.shift(0,l.d*.19f);
            top(rug,l.w*.49f,l.d*.21f,h+.21f,key%5 ? brick : blue);
            for (float s : {-1.f,1.f})
                top(rug.shift(s*l.w*.193f),.16f,l.d*.21f,h+.24f,brass);
            for (int i=-1; i<=1; ++i) {
                const Frame pattern=rug.shift(l.w*.117f*i);
                quad(limestone,{pattern.at(0,-.79f),h+.25f},{pattern.at(.63f),h+.25f},
                     {pattern.at(0,.79f),h+.25f},{pattern.at(-.63f),h+.25f});
            }
        }
    }
}

void Architecture::lighthouse(Lot l, float h, const Paint& p) const {
    const Frame f=l.f;
    const Vec center=f.c;
    // The square keeper's house fills the whole solid footprint.
    box(f,l.w,l.d,.01f,4.08f,p.trim);
    terrace(l,4.08f,p,false);
    door(l.front(),2.45f,3.32f,p,false);
    for (float s : {-1.f,1.f})
        opening(l.front().shift(s*3.64f),.9f,3.08f,2.13f,p,6,true,false);
    const float start=4.24f;
    for (int i=0; i<5; ++i) {
        const float lo=start+i*(h-start)*.2f, hi=lo+(h-start)*.2f;
        const float r=4.71f-i*.40f;
        drum(center,lo,hi,r,r-.4f,16,i%2 ? brick : chalk);
        const Frame pane=f.shift(0,r-.08f);
        arch(pane,.95f,lo+.93f,hi-.46f,ink,6);
        arch(pane.shift(0,.033f),.69f,lo+1.06f,hi-.61f,glass(i+2),6);
    }
    drum(center,h-.61f,h,2.95f,3.87f,16,blue);
    drum(center,h,h+.32f,3.87f,3.87f,16,brick);
    drum(center,h+.32f,h+.73f,2.52f,2.52f,16,blue);
    drum(center,h+.73f,h+3.44f,2.23f,2.23f,16,lamp());
    const float phase=view.realSeconds*.73f;
    for (int i=0; i<16; ++i) {
        const Vec n=direction(i*pi/8.f);
        const Vec a=center+n*3.67f, b=center+direction((i+1)*pi/8.f)*3.67f;
        box({a},.13f,.13f,h+.32f,h+1.18f,blue);
        quad(brass,{a,h+1.12f},{b,h+1.12f},{b,h+1.25f},{a,h+1.25f});
        if (i%2==0) box({center+n*2.31f},.18f,.18f,h+.64f,h+3.46f,blue);
    }
    const Vec n=direction(phase);
    const Frame beam{center+n*2.25f,-right(n),n};
    panel(beam,1.71f,h+.86f,h+3.25f,chalk);
    disk(center+n*3.08f,.78f,h+.35f,glaze(gold,150.f*view.night+25.f));
    drum(center,h+3.44f,h+3.73f,2.83f,2.83f,16,blue);
    drum(center,h+3.73f,h+5.8f,2.83f,.23f,16,brick,false,true);
    drum(center,h+5.8f,h+6.75f,.19f,.06f,8,brass);
}

void Architecture::stadium(Lot l, float h, const Paint& p) const {
    const Frame f=l.f;
    const float ground=3.21f;
    box(f,l.w,l.d,0,ground,p.wall,blue);
    for (int side=0; side<4; ++side,l=l.turn()) {
        Frame face=l.front();
        for (int i=-4; i<=4; ++i) {
            const Frame bay=face.shift(i*3.67f,.04f);
            if (visible(bay)) {
                arch(bay,2.76f,.1f,ground-.15f,shade);
                arch(bay.shift(0,.037f),2.02f,.14f,ground-.44f,glass(5+i));
            }
        }
        // Terraced stands slope towards a small central football pitch.
        const bool touchline=side%2==0;
        const float depth=touchline ? 8.33f : 5.24f;
        const float trim=touchline ? 5.24f : 8.33f;
        for (int i=0; i<6; ++i) {
            const float v=(i+.5f)/6;
            const float section=depth/6;
            const Frame row=face.shift(0,-depth+depth*v);
            const float y=ground+v*(h-ground);
            const Color color=i%3==0 ? p.trim : (touchline ? jade : brick);
            box(row,l.w-2*trim*(1.f-v)+.71f,section+.06f,ground,y,color);
            for (int j=-2; j<=2; ++j) top(row.shift(j*4.21f),.76f,section+.09f,y+.031f,limestone);
        }
        box(face,l.w+.41f,.49f,ground,h,p.wood);
        box(face,l.w+.63f,.72f,h,h+.23f,limestone);
    }
    const float y=ground+.06f;
    top(f,24.6f,18.34f,y,rgb(0x5c9f67));
    for (int i=-3;i<=3;++i) top(f.shift(i*3.4f),1.7f,18.33f,y+.02f,rgb(0x529061));
    for (float s : {-1.f,1.f}) {
        top(f.shift(s*11.05f),.12f,14.14f,y+.06f,chalk);
        top(f.shift(0,s*7.01f),22.22f,.12f,y+.06f,chalk);
        box(f.shift(s*11.39f),.82f,4.61f,y+.12f,y+1.47f,p.trim);
        for (float z : {-1.f,1.f}) {
            const Frame mast=f.shift(s*15.88f,z*15.88f);
            box(mast,.33f,.33f,ground,h+4.31f,shade);
            box(mast,3.39f,.54f,h+3.59f,h+4.87f,shade);
            for (int i=-2; i<=2; ++i)
                box(mast.shift(.61f*i),.45f,.63f,h+3.77f,h+4.73f,lamp());
        }
    }
    disk(f.c,2.28f,y+.06f,chalk,20);
    disk(f.c,2.15f,y+.09f,rgb(0x5c9f67),20);
    top(f,.12f,14.02f,y+.12f,chalk);
}

// Shared stonework, with a distinct silhouette for each destination.
void Architecture::landmark(Lot l, const Building& b, const Paint& p) const {
    const Frame f=l.f;
    const float h=b.height;
    if (b.site==Site::Mosque) { mosque(l,b,p); return; }
    if (b.site==Site::Lighthouse) { lighthouse(l,h,p); return; }
    if (b.site==Site::Stadium) { stadium(l,h,p); return; }
    frontage(l,b,p,h);
    if (cap<=h) return;
    const auto shaft=[&](Frame base, float height, float width, Color c) {
        box(base,width,width,h,height,c);
        box(base,width+.41f,width+.41f,height-.37f,height,brass);
        box(base,width+.62f,width+.62f,height,height+.31f,p.trim);
    };
    const auto clock=[&](Frame tower, float width, float center) {
        for (int i=0; i<4; ++i,tower=tower.turn()) {
            Frame dial=tower.shift(0,width*.5f+.06f);
            if (!visible(dial)) continue;
            const float r=width*.327f;
            for (int j=0; j<16; ++j) {
                const Vec a=direction(j*pi/8.f), end=direction((j+1)*pi/8.f);
                quad(lamp(),{dial.c,center},{dial.at(a.x*r),center+a.y*r},
                     {dial.at(end.x*r),center+end.y*r},{dial.c,center});
                if (j%4==0) diamond(dial.shift(a.x*r*.82f,.033f),center+a.y*r*.82f,.22f,.22f,ink);
            }
            // One simulated minute elapses per second from 16:30.
            const float minutes=990.f+view.seconds;
            const auto hand=[&](float period, float size, float reach, float offset) {
                const Vec axis=direction(pi*.5f-minutes*2*pi/period);
                const Vec n=right(axis)*size;
                auto at=[&](Vec v) -> Point { return {dial.at(v.x,offset),center+v.y}; };
                quad(ink,at(-n),at(n),at(axis*reach+n),at(axis*reach-n));
            };
            hand(720.f,.086f,r*.54f,.06f);
            hand(60.f,.053f,r*.78f,.086f);
        }
    };
    const auto skylight=[&](Frame where, float w, float d, int bays, Color border) {
        greenhouse({where,w,d},h+.18f,2.61f,border,bays);
    };
    switch (b.site) {
    case Site::Depot: {
        terrace(l,h,p,false);
        // An oversized enamel envelope above the dispatch office.
        const Frame badge=f.shift(0,l.d*.16f).back();
        const float y=h+.36f;
        box(badge,11.33f,6.79f,h+.17f,y,jade);
        top(badge,10.65f,6.15f,y+.05f,brass);
        top(badge,10.23f,5.73f,y+.09f,limestone);
        for (float s : {-1.f,1.f}) {
            const Vec at=badge.at(s*5.14f,-2.92f);
            quad(jade,{at,y+.12f},{badge.at(0,1.11f),y+.12f},
                      {badge.at(0,.58f),y+.12f},{at-badge.z*.54f,y+.12f});
        }
        disk(badge.at(0,.67f),.71f,y+.16f,brick);
        disk(badge.at(0,.67f),.36f,y+.19f,brass);
        for (float s : {-1.f,1.f}) {
            const Frame room=f.shift(s*7.52f,-3.77f);
            box(room,5.36f,5.89f,h+.18f,h+1.71f,p.wall);
            tileRoof({room,5.36f,5.89f},h+1.71f,1.41f,p.roof);
        }
        return;
    }
    case Site::Observatory: {
        terrace(l,h,p,false);
        drum(f.c,h+.14f,h+1.63f,8.26f,8.26f,16,blue);
        drum(f.c,h+1.63f,h+1.93f,8.49f,8.49f,16,brass);
        dome(f.c,h+1.93f,7.47f,blue,false);
        const Vec n=direction(-.68f);
        const Frame slot{f.c,-right(n),n};
        // The shutter follows the dome profile.
        for (int i=0; i<10; ++i) {
            const float a=(i-5)*pi*.08f, z=a+pi*.08f;
            const float lo=h+3.25f+6.82f*std::cos(a), hi=h+3.25f+6.82f*std::cos(z);
            const float v=7.71f*std::sin(a), w=7.71f*std::sin(z);
            quad(ink,{slot.at(-1.33f,v),lo},{slot.at(1.33f,v),lo},
                     {slot.at(1.33f,w),hi},{slot.at(-1.33f,w),hi});
            for (float s : {-1.f,1.f}) {
                quad(brass,{slot.at(1.21f*s,v),lo+.05f},{slot.at(1.44f*s,v),lo+.05f},
                      {slot.at(1.44f*s,w),hi+.05f},{slot.at(1.21f*s,w),hi+.05f});
            }
        }
        return;
    }
    case Site::Council: case Site::Station: {
        terrace(l,h,p,true);
        const bool civic=b.site==Site::Council;
        const Frame tower=f.shift(0,l.d*.23f);
        const float width=civic ? 8.f : 5.52f, height=h+(civic ? 6.76f : 4.8f);
        shaft(tower,height,width,civic ? p.wall : p.wood);
        clock(tower,width,h+(height-h)*.48f);
        if (civic) dome(tower.c,height+.31f,width*.51f,jade,false);
        else tileRoof({tower,width,width},height+.31f,3.07f,brick);
        skylight(f.shift(0,-l.d*.21f),l.w*.82f,l.d*.31f,4,p.wood);
        return;
    }
    case Site::Souk: {
        terrace(l,h,p,true);
        // Covered bazaars are punctuated by lantern domes and textiles.
        constexpr Color canvas[] = {brick,brass,jade};
        for (int i=-1;i<=1;++i) {
            const Frame vault=f.shift(i*8.62f);
            for (int n=-1; n<=1; ++n) {
                const Frame lantern=vault.shift(0,n*8.14f);
                const float r=(i==0 && n==0) ? 3.64f : 2.82f;
                disk(lantern.at(.84f,.57f),r*1.23f,h+.22f,glaze(ink,69),16);
                drum(lantern.c,h+.18f,h+.97f,r*1.03f,r,12,sandstone);
                dome(lantern.c,h+.97f,r,(i+n)%2 ? jade : brick,false);
            }
            awning(vault.shift(0,l.d*.5f-1.85f),7.98f,h+1.28f,2.38f,canvas[i+1],9);
        }
        return;
    }
    case Site::Clinic: {
        terrace(l,h,p,false);
        const Frame pad=f.shift(-2.83f);
        disk(pad.c,7.37f,h+.22f,jade,24);
        disk(pad.c,6.85f,h+.26f,chalk,24);
        top(pad,2.56f,10.5f,h+.29f,jade);
        top(pad,10.5f,2.56f,h+.29f,jade);
        for (float s : {-1.f,1.f}) tank(f.shift(7.36f,4.27f*s),h+.18f,1.79f,turquoise);
        return;
    }
    case Site::Archive: case Site::Library: {
        terrace(l,h,p,true);
        const bool library=b.site==Site::Library;
        const Frame center=f.shift(0,-1.63f);
        skylight(center,library ? 10.1f : 13.54f,l.d*.66f,library ? 1 : 3,p.wood);
        for (float s : {-1.f,1.f}) {
            const Frame wing=f.shift(s*l.w*.343f);
            shaft(wing,h+2.04f,4.65f,p.accent);
            if (library) dome(wing.c,h+2.35f,2.56f,jade,false);
            else tileRoof({wing,4.65f,4.65f},h+2.35f,1.8f,brick);
        }
        return;
    }
    case Site::Museum: {
        terrace(l,h,p,false);
        const float level=h+1.05f;
        // Overlapping sail forms face the sea.
        for (int i=-1; i<=1; ++i) {
            const Frame sail=f.shift(i*7.42f);
            box(sail,6.79f,17.81f,h+.18f,level,blue);
            const float peak=level+6.5f-i*1.4f;
            const Point front{sail.at(-3.34f,8.91f),level};
            const Point back{sail.at(-3.34f,-8.91f),level};
            const Point high{sail.at(3.34f,2.97f),peak};
            const Point low{sail.at(3.34f,-8.91f),level};
            quad(chalk,front,back,high,high);
            quad(limestone,back,low,high,high);
            quad(turquoise,low,front,high,high);
            box(sail.shift(3.34f,2.97f),.21f,.21f,level,peak+.49f,brass);
        }
        return;
    }
    case Site::Terminal: case Site::Garden: case Site::Orchard: {
        const bool terminal=b.site==Site::Terminal;
        terrace(l,h,p,false);
        skylight(f,l.w*.86f,l.d*.77f,terminal ? 4 : 2,terminal ? blue : jade);
        if (terminal) for (float s : {-1.f,1.f})
            shaft(f.shift(s*9.35f,7.27f),h+4.87f,3.12f,brick);
        return;
    }
    case Site::School: {
        terrace(l,h,p,false);
        for (int i=-1; i<=1; ++i) {
            const Frame wing=f.shift(i*9.15f);
            box(wing,7.23f,17.13f,h+.15f,h+1.42f,p.accent);
            tileRoof({wing,7.23f,17.13f},h+1.42f,2.13f,i==0 ? p.wood : brick);
        }
        return;
    }
    case Site::Bakery: case Site::TeaHouse: case Site::Printshop: case Site::Bridge: {
        terrace(l,h,p,false);
        const bool tea=b.site==Site::TeaHouse;
        const Frame hut=f.shift(0,-l.d*.14f);
        const float w=l.w*.71f, d=l.d*.47f;
        box(hut,w,d,h+.18f,h+1.57f,p.wall);
        tileRoof({hut,w,d},h+1.57f,1.91f,tea ? jade : p.roof);
        if (tea || b.site==Site::Printshop) {
            awning(f.shift(0,l.d*.19f),w,h+1.91f,l.d*.22f,tea ? jade : blue,11);
        } else {
            for (float s : {-1.f,1.f}) {
                const Frame vent=f.shift(s*l.w*.34f,l.d*.22f);
                shaft(vent,h+3.1f,1.45f,p.accent);
                top(vent,1.21f,1.21f,h+3.44f,shade);
            }
        }
        return;
    }
    default: roof(l,b,p); return;
    }
}

// Follow the camera ray from the player's feet. The cost of cutting a roof
// falls continuously as the ray approaches a wall. The absolute distances
// are piecewise linear, so it suffices to sample the four edge crossings.
float Architecture::cutHeight(Rect r) const {
    if (!view.cutaway) return 1000.f;
    const Vec p=view.player;
    const Vec slope=(eye-p)/std::max(1.f,view.camera.position.y);
    if ((slope.y>=0 && p.y>r.y+r.h) || (slope.y<0 && p.y<r.y)) return 1000.f;

    const float x0=r.x-1.2f, x1=r.x+r.w+1.2f;
    const float z0=r.y-1.45f, z1=r.y+r.h+1.45f;
    float best=1000.f;
    const auto consider=[&](float y) {
        if (y<0 || y>=best || y>view.camera.position.y) return;
        const Vec q=p+slope*y;
        const float dx=std::abs(q.x-std::clamp(q.x,x0,x1));
        const float dz=std::abs(q.y-std::clamp(q.y,z0,z1));
        best=std::min(best,y+4.5f*(dx+dz));
    };
    consider(0);
    if (std::abs(slope.x)>.0001f) {
        consider((x0-p.x)/slope.x);
        consider((x1-p.x)/slope.x);
    }
    if (std::abs(slope.y)>.0001f) {
        consider((z0-p.y)/slope.y);
        consider((z1-p.y)/slope.y);
    }
    return std::max(.52f,best);
}

// The slice is diagrammatic. A low-contrast floor plan makes the collision
// boundary legible while keeping all props beneath the player's sightline.
void Architecture::section(Lot l, const Building& b, const Paint& p, float y) const {
    const Frame f=l.f;
    const bool depot=b.site==Site::Depot;
    const Color floor=blend(ink,p.wood,.23f);
    const Color stone=blend(shade,p.wall,.48f);
    top(f,l.w,l.d,y+.018f,light(p.wall,.79f));
    top(f,l.w-.54f,l.d-.54f,y+.042f,shade);
    top(f,l.w-1.23f,l.d-1.23f,y+.067f,floor);
    for (int i=-1; i<=1; ++i) {
        const Frame room=f.shift(i*l.w*.301f);
        const Frame rug=room.shift(0,l.d*.25f);
        const float w=std::min(4.8f,l.w*.18f), d=std::min(4.7f,l.d*.24f);
        const Color cloth=blend(floor,i==0 ? jade : brick,.59f);
        top(rug,w,d,y+.092f,cloth);
        top(rug,w-.37f,d-.37f,y+.117f,blend(cloth,floor,.38f));
        for (float s : {-1.f,1.f}) {
            const Frame column=room.shift(l.w*.086f*s);
            top(column,l.w*.129f,.32f,y+.102f,stone);
            const Frame tracery=rug.shift(0,d*.34f*s);
            top(tracery,w-.48f,.115f,y+.139f,blend(cloth,brass,.48f));
        }
    }
    for (float s : {-1.f,1.f}) {
        const Frame wall=f.shift(l.w*.15f*s);
        top(wall,.33f,l.d-1.16f,y+.12f,stone);
        const Frame counter=f.shift(l.w*.298f*s,-l.d*.22f);
        top(counter,l.w*.19f,l.d*.19f,y+.098f,shade);
        top(counter,l.w*.17f,l.d*.16f,y+.122f,light(cedar,.77f));
        if (depot) {
            // Wrapped packages stacked on the depot sorting tables.
            for (int n=-1; n<=1; ++n) {
                const Frame parcel=counter.shift(n*1.19f,n%2 ? .16f : -.54f);
                const float size=n%2 ? .96f : .8f;
                top(parcel,size,size,y+.147f,light(n==0 ? sandstone : brass,.78f));
                top(parcel,.10f,size,y+.173f,light(limestone,.87f));
                top(parcel,size,.11f,y+.173f,light(limestone,.87f));
            }
            const Frame desk=f.shift(l.w*.307f*s,l.d*.25f);
            top(desk,3.19f,2.31f,y+.163f,light(cedar,.74f));
            for (float side : {-1.f,1.f}) {
                const Frame parcel=desk.shift(.83f*side,.13f);
                top(parcel,1.16f,1.23f,y+.191f,light(sandstone,.87f));
                top(parcel,.14f,1.23f,y+.216f,light(limestone,.91f));
                top(parcel,1.16f,.12f,y+.216f,light(limestone,.91f));
            }
        }
    }
}

void Architecture::city(const City& city) {
    const Frustum field(view.camera);
    // Signs and awnings are two-sided. The world pass restores culling.
    rlDisableBackfaceCulling();
    rlBegin(RL_QUADS);
    for (const Building& b : city.buildings) {
        if (b.site==Site::Fountain) continue; // Rendered with the surrounding plaza.
        const Rect r=b.box;
        const float x=std::clamp(view.focus.x,r.x,r.x+r.w);
        const float z=std::clamp(view.focus.y,r.y,r.y+r.h);
        const float distance2=lengthSq(Vec{x,z}-view.focus);
        const float range=view.radius+3.f+std::max(0.f,b.height-10.f)*.58f;
        if (distance2>range*range) continue;

        cap=1000.f;
        shadow(r,b.height);
        if (b.site==Site::Mosque) {
            const Vec lightDir{.48f,.32f};
            const Vec axis=unit(lightDir);
            const Color shadeCast=glaze(rgb(0x2b233f),60.f*(1.f-.54f*view.night-.22f*view.wet));
            for (float side : {-1.f,1.f}) {
                const Vec base{r.center().x+side*(r.w*.5f-2.34f),r.y+r.h-2.37f};
                const Vec a=base+lightDir*8.f, end=base+lightDir*21.f;
                top({(a+end)*.5f,-right(axis),axis},2.53f,distance(a,end),.028f,shadeCast);
                disk(end,1.38f,.029f,shadeCast);
            }
        }
        const float elevation=b.height+(b.site==Site::Count ? 6.f : 16.f);
        if (field.excludes(r,elevation,eye,view.camera.position.y)) continue;
        cap=cutHeight(r);
        if (cap>elevation) cap=1000.f;
        close=distance2<45.f*45.f;
        const Lot l=orient(city,b);
        const Paint p=paint(b);
        if (b.site==Site::Count) {
            frontage(l,b,p,b.height);
            roof(l,b,p);
        } else {
            landmark(l,b,p);
        }

        // Give the cut a masonry rim, showing the building footprint clearly.
        float wall=b.height;
        if (b.site==Site::Mosque) wall*=.67f;
        if (b.site==Site::Lighthouse) wall=4.08f;
        if (b.site==Site::Stadium) wall=3.21f;
        if (cap<wall) {
            const float y=cap;
            cap=1000.f;
            section(l,b,p,y);
        }
    }
    rlEnd();
}

} // namespace

void drawArchitecture(const City& city, const View& view) {
    Architecture(view).city(city);
}

} // namespace safira


