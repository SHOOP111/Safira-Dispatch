#include "paint.hpp"

namespace safira::streets {
namespace {

constexpr float sea = -1.14f;
constexpr float quay = extent;
constexpr float bridgeX = grid(7)+pitch*.5f;
constexpr float pierX = grid(5)+pitch*.5f;
constexpr Color deep{21, 113, 136, 255};
constexpr Color shallow{51, 181, 173, 255};
constexpr Color foam{195, 245, 215, 255};
constexpr Color wood{177, 111, 73, 255};
constexpr Color sandstone{214, 167, 123, 255};
constexpr Frame borders[] = {
    {{0,0},{0,1}}, {{extent,0},{-1,0}}, {{extent,extent},{0,-1}}
};

void gulls(const Scene& scene, bool shadows) {
    constexpr Color feather{249,246,226,255};
    constexpr Color pearl{183,210,215,255};
    const float t = scene.v.realSeconds;
    for (int sector = 1; sector < blocks; sector += 2) {
        const Vec origin{grid(sector)+pitch*.5f,quay+14};
        if (!scene.visible(origin,41)) continue;
        for (int i = 0; i < 4; ++i) {
            // A loose trail follows the lead bird. The tangent of each ellipse
            // gives its heading, even as it banks around the end of the pier.
            const float a = t*.264f-.14f*i+sector*1.17f;
            const float rx = 23.f+1.5f*i, rz = 7.84f+(i%2 ? 1.7f : -.42f);
            const Vec p = origin+Vec{rx*std::cos(a),rz*std::sin(a)};
            if (!scene.visible(p,13)) continue;
            const Vec heading = unit({-rx*std::sin(a),rz*std::cos(a)});
            const float y = 6.88f+i*.71f+.45f*std::sin(2.f*a);
            if (shadows) {
                const Frame s{p+sunCast*(y-sea),heading};
                flat(s(.04f,-1),s(.2f,0),s(.04f,1),s(-.14f,0),sea,scene.shadow(88));
                patch(s.p,.77f,.16f,sea,scene.shadow(76),heading);
                continue;
            }
            const Frame f{p,heading};
            const float beat = std::sin(t*9.7f+2.48f*i)*std::max(0.f,std::sin(a*3.5f+i));
            const float bank = .18f*std::cos(a);
            for (float side : {-1.f,1.f}) {
                const Vector3 shoulder = xyz(f(.34f,0),y);
                const Vector3 tail = xyz(f(-.47f,side*.134f),y+.058f);
                const Vector3 joint = xyz(f(.105f,.51f*side),y+.18f+.12f*beat+side*bank*.5f);
                const Vector3 rear = xyz(f(-.172f,.53f*side),joint.y-.04f);
                const Vector3 tip = xyz(f(-.27f,1.07f*side),y+.12f+.46f*beat+side*bank);
                quad(shoulder,joint,rear,tail,side > 0 ? feather : pearl);
                tri(joint,rear,tip,feather);
                tri(rear,tip,xyz(f(-.33f,.93f*side),tip.y),iron);
            }
            tri(xyz(f(.47f,0),y+.03f),xyz(f(.26f,.073f),y),xyz(f(.26f,-.073f),y),brass);
        }
    }
}

void swells(const Scene& scene) {
    const float t = scene.v.realSeconds;
    const float reach = scene.v.radius+12.f;
    const int first = static_cast<int>(std::floor((scene.v.focus.x-reach)/10));
    const int last = static_cast<int>(std::ceil((scene.v.focus.x+reach)/10));
    const int rows = static_cast<int>(std::ceil((scene.v.focus.y+reach-quay)/6));
    for (int row = 0; row < rows; ++row) {
        const float d = row*6.f;
        for (int i = first; i <= last; ++i) {
            const Vec p{i*10.f,quay+d+3};
            if (!scene.visible(p,10)) continue;
            const unsigned key = seed(i,row);
            const float phase = .79f*t+11.f*random01(key);
            const float glint = .5f+.5f*std::sin(phase);
            const Color tint = blend(shallow,deep,std::min(1.f,.03f*d));
            const Vec a = p+Vec{-5,-3}, b = p+Vec{5,-3};
            const Vec c = p+Vec{5,3}, e = p+Vec{-5,3};
            const Vec m = p+Vec{std::cos(phase)*2.f,std::sin(phase)};
            tri(xyz(a,sea),xyz(b,sea),xyz(m,sea),tone(tint,.91f+.16f*glint));
            tri(xyz(b,sea),xyz(c,sea),xyz(m,sea),tone(tint,.95f+.07f*glint));
            tri(xyz(c,sea),xyz(e,sea),xyz(m,sea),tone(tint,1.f-.09f*glint));
            tri(xyz(e,sea),xyz(a,sea),xyz(m,sea),tone(tint,1.08f-.07f*glint));
            const int highlights = scene.close(p) ? 4 : 2;
            for (int j = 0; j < highlights; ++j) {
                const float u = 4.f*random01(key+763u*j);
                const Vec q = p+Vec{u*2-4,.62f*std::sin(phase)+j*1.28f-2.03f};
                const float k = .5f+.5f*std::sin(phase*2.f+j);
                patch(q,.32f+2.12f*k,.061f+.049f*k,sea,opacity(foam,161.f*k));
                if (k > .84f) patch(q+Vec{.47f,.23f},.87f,.076f,sea,opacity(bone,161));
            }
        }
    }
    patch({extent*.5f,quay+.88f},extent,1.76f,sea,opacity(iron,129));
    patch({extent*.5f,quay+1.06f},extent,.13f,sea,opacity(foam,117));
}

void promenade(Scene& scene) {
    if (scene.v.focus.y + scene.v.radius < quay-14) return;
    patch({extent*.5f,quay-3.75f},extent,7.5f,.033f,{238,198,148,255});
    for (float d : {1.21f,6.42f}) {
        patch({extent*.5f,quay-d},extent,.37f,.035f,enamel);
        patch({extent*.5f,quay-d-.27f},extent,.093f,.035f,bone);
    }
    patch({extent*.5f,quay-.42f},extent,.84f,.037f,bone);
    for (int i = 0; i < static_cast<int>(extent/4); ++i) {
        const Vec p{i*4.f+2,quay-4.f};
        if (!scene.visible(p,11)) continue;
        patch(p,.057f,7.5f,.036f,opacity(ink,47));
        patch(p+Vec{0,2.78f},.48f,.48f,.037f,bone,radial(1,8));
        patch(p+Vec{0,2.78f},.25f,.25f,.038f,clay,radial(1,8));
    }
    for (int i = 0; i < blocks; ++i) {
        const float x = grid(i)+pitch*.5f;
        if (!scene.visible({x,quay},36)) continue;
        mosaic({x,quay-3.8f},3.06f,enamel);
        for (float side : {-1.f,1.f}) {
            scene.place({Kind::Palm,{x+side*17.5f,quay-5.34f},{1,0},seed(i,side>0),1.2f});
            scene.place({Kind::Bench,{x+side*12.f,quay-2.17f},{-1,0}});
            scene.place({Kind::Lantern,{x+side*6.93f,quay-1.94f}});
        }
    }
}

void uplands(Scene& scene, Frame f) {
    if (dot(scene.v.focus-f.p,right(f.x)) < -scene.v.radius-13.f) return;
    patch(f(extent*.5f,-4.02f),extent,7.56f,.035f,{169,181,101,255},f.x);
    for (int i = 0; i < 44; ++i) {
        const float a = 8.f+16.f*i;
        if (!scene.visible(f(a,0),23)) continue;
        const unsigned key = seed(i,static_cast<int>(f.x.x*3+f.x.y));
        patch(f(a,-6.61f),16,.17f,.036f,bone,f.x);
        const Kind species = i%3 ? Kind::Cypress : Kind::Orange;
        scene.place({species,f(a,-4.58f),f.x,key,1.09f});
        scene.place({Kind::Cypress,f(a+5.6f,8.83f),f.x,key^684u,1.69f});
        scene.place({Kind::Cypress,f(a,8.16f),f.x,key^852u,1.13f});
        scene.place({Kind::Cypress,f(a-7.21f,14.63f),f.x,key^149u,1.77f});
        patch(f(a,1.07f),16,2.14f,.011f,scene.shadow(),f.x);
    }
}

void hills(const Scene& scene, Frame f) {
    if (dot(scene.v.focus-f.p,right(f.x)) < -scene.v.radius-3) return;
    for (int i = -2; i <= 24; ++i) {
        const float a = i*31.f;
        if (!scene.visible(f(a,16),58)) continue;
        const unsigned key = seed(i+14,static_cast<int>(f.x.x*7+f.x.y));
        for (int j = 0; j < 3; ++j) {
            const float r = 23.f+8.f*j;
            const Vec p = f(a+6.1f*j,27.f+j*32.f+random01(key)*4.2f);
            if (p.y > quay-14.f) continue;
            const Color rock = blend({169,163,109,255},{114,139,128,255},j*.39f);
            const float rise = 7.f+7.8f*j+9.2f*random01(key+741u*j);
            taper(p,p+f.x*6.4f,r,r*.32f,-.31f,rise,rock,7);
        }
    }
    for (int i = 0; i < static_cast<int>(extent/6); ++i) {
        const Vec p = f(3+i*6.f,.13f);
        if (!scene.visible(p,7)) continue;
        box(p,6,.54f,0,.78f,sandstone,f.x);
        box(p,6,.67f,.78f,.89f,bone,f.x);
        box(p+f.x*2.75f,.64f,.75f,0,1.14f,clay,f.x);
    }
}

// Outside the harbor walls, the two ends of the promenade give way to
// irregular shelves of stone. They also close the drop to the lower sea plane
// when the camera looks back toward land from over the water.
void headlands(const Scene& scene, float side) {
    const float start = side < 0 ? 0.f : extent;
    if (std::abs(start-scene.v.focus.x) > scene.v.radius+18) return;
    const float t = scene.v.realSeconds;
    constexpr Color stone{174,147,117,255};
    Vec old{start,quay};
    for (int i = 0; i < 17; ++i) {
        const unsigned key = seed(i+1,side < 0 ? 84 : 129);
        const Vec next{start+side*(i+1)*10.f,quay+3.1f+10.f*random01(key)};
        if (!scene.visible(old,18)) break;
        const Vec highA{old.x,quay-1.52f}, highB{next.x,quay-1.52f};
        const Vec a = old+Vec{0,1.7f}, b = next+Vec{0,1.7f};
        const float k = random01(key+96u);
        flat(highA,highB,next,old,.012f,tone(stone,1.f+.15f*k));
        quad(xyz(old,.012f),xyz(next,.012f),xyz(b,sea),xyz(a,sea),tone(stone,.68f+.14f*k));
        const Vec crest{0,.36f+.17f*std::sin(t*1.42f+i)};
        flat(a,b,b+crest,a+crest,sea+.04f,opacity(foam,157));
        const Vec rock = (a+b)*.5f+Vec{0,1.2f+3.f*random01(key+795u)};
        taper(rock,rock+Vec{.41f,.33f},1.65f+k,.56f+k,sea,sea+1.54f*k+.07f,tone(stone,.93f),6);
        old = next;
    }
}

void ferry(const Scene& scene) {
    // The channel lies beyond the end of Customs Bridge.
    constexpr float spacing = 296;
    const float progress = std::fmod(2.93f*scene.v.realSeconds+89.f,spacing);
    const float y = sea+.89f+.06f*std::sin(scene.v.realSeconds*1.56f);
    for (int i = -1; i < 4; ++i) {
        const Frame f{{progress+spacing*i,quay+69}};
        if (!scene.visible(f.p,24)) continue;
        box(f.p,12,4.46f,sea,y,enamel);
        box(f.p,12.3f,4.53f,y,y+.26f,bone);
        for (float side : {-1.f,1.f}) {
            const Vec bow = f(8.83f,0);
            wall(f(6,2.23f*side),bow,sea,y,enamel);
            wall(f(6.15f,2.26f*side),bow,y,y+.26f,bone);
            tri(xyz(bow,y+.26f),xyz(f(6.15f,side*2.26f),y+.26f),xyz(f(6.15f,0),y+.26f),bone);
            const float s = .58f*std::sin(scene.v.realSeconds*2.61f+side);
            flat(f(8.86f,0),f(-14.3f,side*(4.66f+s)),f(-3.78f,side*3.37f),f(6,2.35f*side),
                 sea+.025f,opacity(foam,119));
            stroke(f(-7,side*1.81f),f(-19.4f,side*(2.22f+s)),.34f,sea+.044f,opacity(foam,103));
        }
        box(f.p,9.2f,3.64f,y+.26f,y+1.66f,bone);
        box(f.p,9.31f,3.73f,y+.91f,y+1.57f,iron);
        box(f.p,9.76f,4.05f,y+1.66f,y+1.89f,clay);
        box(f(2.67f,0),2.7f,3.25f,y+1.89f,y+3.05f,iron);
        box(f(2.67f,0),2.96f,3.55f,y+3.05f,y+3.31f,bone);
        for (float side : {-1.f,1.f}) {
            const Vec p = f(-2.81f,side*.92f);
            drum(p,.53f,.41f,y+1.89f,y+3.79f,brass,6);
            drum(p,.46f,.46f,y+3.72f,y+4.02f,iron,6);
            drum(f(3.93f,side*1.42f),.23f,.23f,y+3.32f,y+3.49f,side > 0 ? brass : clay,6);
        }
    }
}

void jetty(const Scene& scene, float x, int count) {
    const float span = count*3.f;
    if (!scene.visible({x,quay+span*.5f},span*.5f+7)) return;
    box({x,quay+span*.5f},3.61f,span,-.28f,.09f,wood);
    for (int i = 0; i < count*6; ++i) {
        patch({x,quay+.25f+.5f*i},3.63f,.42f,.114f,tone(wood,1.23f-.061f*(i%3)));
    }
    for (int i = 0; i <= count; ++i) {
        for (float side : {-1.f,1.f}) {
            const Vec p{x+side*1.83f,quay+i*3.f};
            drum(p,.196f,.182f,sea,.68f,wood,6);
            drum(p,.20f,.20f,.57f,.69f,bone,6);
        }
    }
}

void customsBridge(const Scene& scene) {
    if (!scene.visible({bridgeX,quay+21},39)) return;
    // A striped harbor checkpoint marks the limit of the playable shore.
    box({bridgeX,quay+.44f},8.93f,.61f,0,.92f,bone);
    for (int i = -4; i <= 4; ++i) {
        box({bridgeX+i*.98f,quay+.44f},.54f,.65f,.44f,.96f,clay);
    }
    box({bridgeX,quay+22},10,44,-.48f,.094f,iron);
    patch({bridgeX,quay+22},8.71f,44,.102f,{102,114,123,255});
    for (int i = 0; i < 11; ++i) {
        patch({bridgeX,quay+i*4.f+2},.16f,2.48f,.118f,brass);
    }
    for (float side : {-1.f,1.f}) {
        const float x = bridgeX+4.65f*side;
        box({x,quay+22},.34f,44,.67f,.92f,enamel);
        for (int i = 0; i < 12; ++i) {
            const Vec p{x,quay+4.f*i};
            const bool high = i%4 == 2;
            box(p,high ? .88f : .34f,high ? 1.03f : .38f,sea,high ? 4.72f : 1.18f,sandstone);
            if (high) {
                box(p,1.14f,1.25f,4.72f,5.02f,bone);
                drum(p,.76f,0,5.02f,5.78f,enamel,8);
            }
        }
    }
    box({bridgeX,quay+51},23,14,sea,.136f,sandstone);
    box({bridgeX-4,quay+51},10,6,.136f,3.56f,bone);
    box({bridgeX-4,quay+51},11,7,3.56f,4.31f,enamel);
    for (int i = 0; i < 3; ++i) {
        box({bridgeX+5,quay+46.5f+3.83f*i},7,3,.136f,2.77f,i%2 ? clay : brass);
    }
}

void skiff(const Scene& scene, Frame f, Color hull, bool sail) {
    if (!scene.visible(f.p,10)) return;
    const float t = scene.v.realSeconds;
    const float y = sea+.58f+.11f*std::sin(t*1.9f+f.p.x);
    patch(f(.42f,.51f),6.6f,2.64f,sea+.01f,opacity(iron,117),f.x);
    for (float side : {-1.f,1.f}) {
        const Vec a = f(-2.66f,1.15f*side), b = f(1.41f,1.18f*side), tip = f(3.45f,0);
        wall(a,b,sea,y,tone(hull,.73f));
        wall(b,tip,sea,y,hull);
        tri(xyz(f(1.41f,0),y),xyz(b,y),xyz(tip,y),bone);
    }
    wall(f(-2.66f,-1.15f),f(-2.66f,1.15f),sea,y,hull);
    patch(f(-.63f,0),4.09f,2.34f,y,bone,f.x);
    patch(f(-.63f,0),3.61f,1.98f,y+.015f,hull,f.x);
    if (sail) {
        drum(f.p,.089f,.073f,y,y+5.46f,wood,6);
        const Vec foot = f(-2.32f,.99f+.18f*std::sin(t));
        tri(xyz(f.p,y+.57f),xyz(f.p,y+5.24f),xyz(foot,y+.74f),bone);
        tri(xyz(f(.27f,0),y+.54f),xyz(f(.26f,0),y+4.3f),xyz(f(2.69f,-.44f),y+.71f),hull);
        tri(xyz(f.p,y+5.47f),xyz(f.p,y+4.91f),xyz(f(-1.16f,.32f),y+5.31f),clay);
    } else {
        box(f(-.86f,0),1.93f,1.67f,y+.018f,y+.93f,iron,f.x);
        box(f(-.86f,0),2.08f,1.84f,y+.93f,y+1.12f,bone,f.x);
        box(f(1.2f,0),.61f,1.59f,y+.018f,y+.21f,wood,f.x);
    }
}

} // namespace

void beyondCity(const Scene& scene) {
    const auto& v = scene.v;
    // Keep the sea and hills out of the fill cost of interior city frames.
    if (v.focus.y+v.radius > quay-5) {
        patch({extent*.5f,quay+196},extent+800,408,sea,deep);
        swells(scene);
        gulls(scene,true);
    }
    constexpr Color meadow{152,166,96,255};
    if (v.focus.x < v.radius+1) patch({-199,extent*.5f},402,extent,0,meadow);
    if (v.focus.x+v.radius > extent-1) patch({extent+199,extent*.5f},402,extent,0,meadow);
    if (v.focus.y < v.radius+1) patch({extent*.5f,-199},extent+800,402,0,meadow);
}

void coastline(Scene& scene) {
    for (const auto& f : borders) uplands(scene,f);
    promenade(scene);
}

void seafront(const Scene& scene) {
    for (const auto& f : borders) hills(scene,f);
    if (scene.v.focus.y+scene.v.radius < quay-9) return;
    for (float side : {-1.f,1.f}) headlands(scene,side);
    ferry(scene);
    gulls(scene,false);
    for (int i = 0; i < static_cast<int>(extent/6); ++i) {
        const Vec p{3.f+i*6.f,quay};
        if (!scene.visible(p,7)) continue;
        box(p,6,.53f,sea,.24f,sandstone);
        box(p,6,.61f,.24f,.36f,bone);
        if (std::abs(p.x-bridgeX)<6 || std::abs(p.x-pierX)<4) continue;
        drum(p,.23f,.18f,.36f,.81f,iron,6);
        drum(p,.25f,.25f,.81f,.94f,brass,6);
    }
    customsBridge(scene);
    for (int i = 0; i < blocks; ++i) {
        const float x = grid(i)+pitch*.5f;
        if (x == bridgeX || !scene.visible({x,quay},53.f)) continue;
        if (i%2 || x == pierX) {
            jetty(scene,x,x == pierX ? 7 : 4);
            skiff(scene,{{x-3.71f,quay+6.6f},{0,1}},clay,false);
            skiff(scene,{{x+3.71f,quay+7.6f},{0,-1}},brass,true);
        } else {
            const float t = .18f*scene.v.realSeconds+i*10.f;
            skiff(scene,{{x+std::sin(t)*11.f,quay+11.6f+1.6f*std::cos(t)},direction(.34f*std::sin(t))},
                  i%4 ? clay : enamel,true);
        }
        for (float side : {-1.f,1.f}) {
            const Vec p{x+side*18.6f,quay+17};
            const float y = sea+.44f+.12f*std::cos(2.f*scene.v.realSeconds+x);
            drum(p,.44f,.29f,sea,y,clay);
            drum(p,.29f,.096f,y,y+.44f,bone);
        }
    }
}

} // namespace safira::streets
