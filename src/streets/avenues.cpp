#include "paint.hpp"
#include "safira/life.hpp"

namespace safira::streets {
namespace {

struct Paving {
    Color stone;
    Color tile;
};

constexpr Paving palette[] = {
    {{208, 193, 167, 255}, { 42, 124, 141, 255}}, // Harbor
    {{234, 190, 150, 255}, {189,  86,  62, 255}}, // Medina
    {{223, 210, 166, 255}, { 64, 133,  93, 255}}, // Gardens
    {{194, 174, 159, 255}, {168,  87,  53, 255}}, // Foundry
    {{228, 203, 166, 255}, { 75, 102, 144, 255}}, // University
    {{228, 206, 181, 255}, {129,  84, 109, 255}}, // Heights
    {{236, 187, 144, 255}, {172,  68,  61, 255}}, // Market
    {{237, 209, 173, 255}, { 24, 118, 117, 255}}, // Civic
    {{233, 214, 180, 255}, { 44, 146, 158, 255}}, // Corniche
};

Paving paving(District district) { return palette[static_cast<int>(district)]; }

Color asphalt(const View& view) {
    return blend({87, 100, 116, 255}, {55, 75, 93, 255}, view.wet);
}

void foundations(const Scene& scene) {
    patch({extent*.5f,extent*.5f}, extent, extent, pavement, {220,199,165,255});
    for (int row = 0; row < blocks; ++row) {
        for (int col = 0; col < blocks; ++col) {
            const Vec p{grid(col)+pitch*.5f,grid(row)+pitch*.5f};
            if (!scene.visible(p,32)) continue;
            const Paving style = paving(districtAt(p));
            patch(p,pitch-roadWidth,pitch-roadWidth,pavement,tone(style.stone,.93f));
            if (!scene.visible(p,18)) continue;
            // A quieter pattern runs through the gaps between houses and courtyards.
            for (int i = -5; i <= 5; ++i) {
                patch(p+Vec{3.2f*i,0},.046f,35,pavement,opacity(ink,26));
                patch(p+Vec{0,3.2f*i},35,.046f,pavement,opacity(ink,26));
            }
        }
    }
}

void arrow(Frame f, Color paint) {
    patch(f(-.45f,0),1.66f,.24f,.012f,paint,f.x);
    tri(xyz(f(.25f,.67f),.012f), xyz(f(.25f,-.67f),.012f), xyz(f(1.41f,0),.012f),paint);
}

void markings(Frame f, const Scene& scene) {
    const Color white{255,247,218,213};
    const Color ochre{255,204,103,222};
    const Color worn{236,236,207,149};
    const bool detail = scene.close(f(28,0));
    for (int i = 0; i < 8; ++i) {
        patch(f(12.25f+4.5f*i,0),2.75f,.16f,.012f,ochre,f.x);
    }
    for (float sign : {-1.f,1.f}) {
        // Local positive x is the direction of travel, with parking on the right.
        const Frame lane{f(28,0),sign*f.x};
        patch(lane(18.3f,2.03f),.22f,3.91f,.012f,white,lane.x);
        for (int i = -6; i <= 6; ++i) {
            patch(lane(20,.94f*i),1.95f,.51f,.012f,white,lane.x);
        }
        arrow({lane(13.2f,2.05f),lane.x},worn);
        for (int i = -1; i <= 1; ++i) {
            const float cx = 14.f*i;
            patch(lane(cx,4.02f),6.1f,.084f,.01f,worn,lane.x);
            for (float end : {-3.05f,3.05f}) {
                patch(lane(cx+end,4.46f),.09f,.93f,.01f,worn,lane.x);
                if (detail) patch(lane(cx+end,6),.09f,.58f,.01f,worn,lane.x);
            }
        }
    }
}

void roadBed(const Scene& scene, Frame f, unsigned key) {
    const auto surface = asphalt(scene.v);
    patch(f(28,0),pitch-roadWidth,roadWidth,0,surface,f.x);
    const bool detail = scene.close(f(28,0));
    for (float side : {-1.f,1.f}) {
        patch(f(28,side*5.25f),pitch-roadWidth,2.5f,.004f,tone(surface,.932f),f.x);
        patch(f(28,side*6.32f),pitch-roadWidth,.36f,.004f,tone(surface,.79f),f.x);
        patch(f(28,side*6.14f),pitch-roadWidth,.055f,.005f,tone(surface,1.22f),f.x);
        if (!detail) continue;
        for (float lane : {1.29f,2.81f}) {
            patch(f(28,side*lane),pitch-roadWidth,.52f,.005f,opacity(ink,14),f.x);
        }
        const float s = side < 0 ? 22.f : 34.f;
        patch(f(s,side*6.15f),1.12f,.48f,.007f,iron,f.x);
        for (int i = -2; i <= 2; ++i) {
            patch(f(s+i*.18f,side*6.15f),.068f,.38f,.008f,tone(surface,1.45f),f.x);
        }
    }
    if (detail) {
        const Vec cover = f(18.7f+(key%8), key%2 ? .64f : -.64f);
        disc(cover,.41f,.41f,.007f,iron);
        ring(cover,.34f,.266f,.008f,tone(surface,1.38f),12);
        for (int i = 0; i < 38; ++i) {
            const float s = 7 + 42*random01(key+i*251u);
            const float t = 11.8f*random01(key+i*769u)-5.9f;
            patch(f(s,t),.12f+.08f*(i%5),.079f,.008f,opacity(i%4 ? bone : ink,18),f.x);
        }
    }
    if (scene.v.wet > .03f) {
        for (int i = 0; i < 10; ++i) {
            const float s = 8+40*random01(key+i*327u);
            const float t = 11.55f*random01(key+i*759u)-5.8f;
            const Vec p = f(s,t);
            const float u = .45f+.23f*(i%4);
            disc(p,u,.38f*u,.008f,{137,192,206,byte(65*scene.v.wet)},8);
            patch(p+Vec{.08f,.19f*u},1.17f*u,.058f,.009f,opacity(bone,101*scene.v.wet));
        }
    }
    markings(f,scene);
}

void planters(Scene& scene, Frame f, District id, unsigned key, Color tile) {
    // The strip from 7.9 to 8.65 metres is reserved for walkers. There is also
    // a gap around 28 metres for doors, objective markers and the parked van.
    const bool arid = id == District::Foundry || id == District::Harbor;
    const bool boulevard = id == District::Civic || id == District::Corniche;
    Kind tree = Kind::Palm;
    if (!boulevard && key%3) {
        tree = (id == District::University || id == District::Heights) ? Kind::Cypress : Kind::Orange;
    }
    const auto add = [&](Kind kind, float x, float scale = 1.f) {
        scene.place({kind,f(x,7.f),f.x,key+static_cast<unsigned>(x),scale,tile});
    };
    add(Kind::Lantern,12.15f);
    if (!arid || key%2 == 0) add(tree,19.62f,.89f+.15f*random01(key));
    const bool stall = (id == District::Market && key%3 != 0) || (id == District::Medina && key%4 == 0);
    if (stall) {
        add(Kind::FruitCart,36.38f);
    } else if (boulevard || id == District::Gardens || (key%3 == 1 && !arid)) {
        add(tree,36.38f,.9f+.15f*random01(key+275u));
    } else {
        add(Kind::Bench,36.38f);
    }
    if (key%4 != 0) add(Kind::FlowerPot,43.6f);
    const bool courier = id == District::Civic || id == District::University;
    if (courier && key%3 == 0) add(Kind::Bicycle,22.87f);
    else if (key%4 == 1 && !arid) add(Kind::Bench,22.87f);
}

void sidewalk(Scene& scene, Frame f, unsigned key) {
    const District district = districtAt(f(28,9));
    const auto [stone,tile] = paving(district);
    const auto band = [&](float y, float width, Color tint) {
        patch(f(28,y),pitch-roadWidth,width,pavement,tint,f.x);
    };
    band(8.5f,4,stone);
    band(7.26f,1.52f,tone(stone,.94f));
    band(6.72f,.44f,tone(stone,1.15f));
    band(6.55f,.1f,bone);
    band(6.97f,.06f,tone(stone,.69f));
    band(9.67f,.22f,blend(stone,tile,.65f));
    band(9.89f,.09f,bone);
    const bool detail = scene.close(f(28,8));
    if (detail) {
        for (int i = 0; i < 21; ++i) {
            patch(f(8+2.f*i,8.5f),.051f,4,pavement,opacity(ink,37),f.x);
        }
        for (int i = 0; i < 8; ++i) {
            const float x = 10.5f+i*5.f;
            patch(f(x,9.67f),.33f,.33f,.037f,bone,direction(pi*.25f));
            patch(f(x,9.67f),.21f,.21f,.038f,tile,direction(pi*.25f));
        }
    }
    for (int i = 0; i < 9; ++i) {
        patch(f(12+4.f*i,6.76f),1.94f,.29f,.037f,blend(stone,tile,.69f),f.x);
    }
    planters(scene,f,district,key,tile);
}

void segment(Scene& scene, Frame f, unsigned key) {
    if (!scene.visible(f(28,0),31.f)) return;
    roadBed(scene,f,key);
    sidewalk(scene,f,key);
    sidewalk(scene,{f(pitch,0),-f.x},key^0x5127d3bu);
}

void crossing(Scene& scene, int col, int row) {
    const Vec p{grid(col),grid(row)};
    if (!scene.visible(p,17)) return;
    const Color road = asphalt(scene.v);
    patch(p,roadWidth,roadWidth,0,road);
    constexpr Vec arms[] = {{1,0},{0,1},{-1,0},{0,-1}};
    for (const Vec arm : arms) {
        const Frame f{p,arm};
        patch(f(8.5f,-8.5f),4,4,pavement,{237,211,175,255},f.x);
        patch(f(8.5f,-8.5f),3.58f,3.58f,pavement,{216,184,152,255},f.x);
        patch(f(8.5f,-8.5f),3.36f,3.36f,pavement,{240,217,184,255},f.x);
    }
    // One pole for every incoming street, on that driver's right.
    const bool approach[] = {col < blocks, row < blocks, col > 0, row > 0};
    for (int i = 0; i < 4; ++i) {
        const Frame f{p,arms[i]};
        if (!approach[i]) {
            patch(f(6.71f,0),.42f,roadWidth,pavement,bone,f.x);
            for (int k = -2; k <= 2; ++k) {
                patch(f(6.72f,k*2.6f),.32f,1.24f,.037f,clay,f.x);
            }
            continue;
        }
        for (float side : {-1.f,1.f}) {
            patch(f(8,side*6.82f),1.95f,.56f,.037f,brass,f.x);
            if (scene.close(p)) {
                for (int j = -2; j <= 2; ++j) {
                    patch(f(8+j*.34f,side*6.82f),.095f,.37f,.039f,bone,f.x);
                }
            }
        }
        const bool ew = (i%2 == 0);
        const unsigned aspect = greenLight(col,row,ew,scene.v.seconds) ? 2u :
            amberLight(col,row,ew,scene.v.seconds) ? 1u : 0u;
        scene.place({Kind::Signal,f(6.92f,-6.92f),f.x,aspect});
    }
}

void streetsAndSquares(Scene& scene, const City& city) {
    foundations(scene);
    for (int row = 0; row <= blocks; ++row) {
        for (int col = 0; col <= blocks; ++col) {
            const Vec p{grid(col),grid(row)};
            if (col < blocks) segment(scene,{p,{1,0}},seed(col,row));
            if (row < blocks) segment(scene,{p,{0,1}},seed(row+117,col+53));
        }
    }
    for (int row = 0; row <= blocks; ++row) {
        for (int col = 0; col <= blocks; ++col) crossing(scene,col,row);
    }
    gardens(scene,city);
    for (const Place& site : city.places) {
        if (!scene.visible(site.pos,6)) continue;
        const float x = std::remainder(site.pos.x-margin,pitch);
        const Vec axis = std::abs(x) < 10 ? Vec{0,1} : Vec{1,0};
        for (float side : {-1.f,1.f}) {
            mosaic(site.pos+axis*(side*4.45f),.91f,paving(site.district).tile);
        }
    }
}

} // namespace
} // namespace safira::streets

namespace safira {

void drawStreets(const City& city, const View& view) {
    streets::Scene scene(view);
    // These surfaces are ordered from sea to road paint to shadows. Keep depth
    // precision for the solids, especially with the camera high above the city.
    rlDrawRenderBatchActive();
    rlDisableDepthTest();
    rlBegin(RL_TRIANGLES);
    streets::beyondCity(scene);
    streets::streetsAndSquares(scene,city);
    streets::coastline(scene);
    streets::propShadows(scene);
    rlEnd();
    rlDrawRenderBatchActive();
    rlEnableDepthTest();
    rlBegin(RL_TRIANGLES);
    streets::seafront(scene);
    streets::props(scene);
    rlEnd();
    rlDrawRenderBatchActive();
}

} // namespace safira
