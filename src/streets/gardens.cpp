#include "paint.hpp"
#include "safira/world.hpp"

namespace safira::streets {

// Two interlocking squares around a radial eight-petal motif.
void mosaic(Vec p, float size, Color accent) {
    const auto square = [&](float s, Color c) {
        patch(p,size*s,size*s,.037f,c);
        patch(p,size*s,size*s,.037f,c,radial(1,8));
    };
    square(1.f,accent);
    square(.89f,bone);
    square(.79f,accent);
    for (int i = 0; i < 8; ++i) {
        const Vec u = radial(i,8)*size;
        const Vec v = right(u)*.084f;
        flat(p,p+u*.215f+v,p+u*.479f,p+u*.215f-v,.038f,i%2 ? bone : brass);
    }
    disc(p,size*.11f,size*.11f,.039f,clay,8);
}

namespace {

constexpr Color grass{161,186,99,255};
constexpr Color hedge{81,137,81,255};

void lawn(const Scene& scene, Vec p, float w, float d, unsigned key) {
    patch(p,w,d,.033f,bone);
    patch(p,w-.3f,d-.3f,.034f,hedge);
    patch(p,w-.8f,d-.8f,.035f,blend(grass,hedge,random01(key)*.27f));
    if (!scene.close(p)) return;
    for (int i = 0; i < 24; ++i) {
        const Vec u{(w-1.5f)*(random01(key+i*253u)-.5f), (d-1.5f)*(random01(key+i*697u)-.5f)};
        patch(p+u,.29f+.12f*(i%4),.13f,.036f,opacity(i%3 ? hedge : bone,68),radial(i,8));
    }
    for (int i = 0; i < 16; ++i) {
        const float sign = i%2 ? 1.f : -1.f;
        const Vec q = p+Vec{(w-1.55f)*(random01(key+i*473u)-.5f),sign*(d*.5f-.59f)};
        disc(q,.22f,.21f,.037f,hedge,6);
        disc(q,.115f,.115f,.038f,(i+key)%3 ? Color{246,116,102,255} : bone,5);
    }
}

void park(Scene& scene, Vec center, District id, unsigned key) {
    const bool civic = id == District::Civic;
    const bool cypress = id == District::Heights || id == District::University;
    const Kind tree = cypress ? Kind::Cypress : civic ? Kind::Palm : Kind::Orange;
    for (int i = 0; i < 4; ++i) {
        const Frame f{center,radial(i,4)};
        lawn(scene,f(9.75f,9.75f),15.1f,15.1f,key+i*17u);
        scene.place({tree,f(13.8f,13.8f),f.x,key+i,1.16f});
        scene.place({tree,f(13.8f,5.36f),f.x,key+i*657u,.85f});
        scene.place({i%2 ? Kind::Orange : Kind::Palm,f(5.f,12.7f),f.x,key+83u*i,.95f});
        scene.place({Kind::Lantern,f(5.3f,5.3f),f.x});
        scene.place({Kind::Bench,f(8.71f,2.77f),-f.x});
        scene.place({Kind::FlowerPot,f(10.33f,2.77f)});
    }
    disc(center,6,6,.036f,bone,16);
    ring(center,6,5.63f,.037f,enamel);
    ring(center,5.3f,5.17f,.037f,clay);
    mosaic(center,6.87f,civic ? enamel : clay);
}

void plaza(Scene& scene, Vec center, const Building& b) {
    const auto key = static_cast<unsigned>(b.seed);
    if (b.site == Site::Fountain) {
        scene.place({Kind::Fountain,b.box.center()});
        disc(center,8.4f,8.4f,.034f,bone,24);
        ring(center,8.4f,7.94f,.035f,enamel,24);
        ring(center,7.63f,7.48f,.036f,brass,24);
        mosaic(center,9.56f,enamel);
        for (int i = 0; i < 4; ++i) {
            const Frame f{center,radial(i,4)};
            lawn(scene,f(12,12),9,9,key+i);
            scene.place({Kind::Palm,f(12,12),f.x,key+i,1.16f});
            scene.place({Kind::Bench,f(6,12),-right(f.x)});
            scene.place({Kind::Lantern,f(7.2f,7.2f),f.x});
        }
    } else if (b.site == Site::Garden || b.site == Site::Orchard) {
        const bool grove = b.site == Site::Orchard;
        for (float side : {-1.f,1.f}) {
            const Vec p = center+(grove ? Vec{-6.29f,9.f*side} : Vec{9.f*side,6.29f});
            lawn(scene,p,grove ? 20 : 15,grove ? 15 : 20,key);
            for (int i = -1; i < 2; ++i) {
                const Vec offset = grove ? Vec{i*6.4f,3.6f} : Vec{3.6f,i*6.4f};
                scene.place({Kind::Orange,p+offset,{1,0},key+i*83u,1.19f});
                scene.place({grove ? Kind::Orange : Kind::Cypress,p-offset,{1,0},key+i*567u,.98f});
            }
        }
    } else if (b.site == Site::Lighthouse || b.site == Site::Observatory) {
        const bool cape = b.site == Site::Lighthouse;
        for (float side : {-1.f,1.f}) {
            const Vec p = center+Vec{9.4f*side,-10.78f};
            lawn(scene,p,14,11,key);
            scene.place({cape ? Kind::Palm : Kind::Cypress,p,{1,0},key,1.32f});
            scene.place({Kind::Lantern,p+Vec{4.7f*side,4}});
        }
        if (cape) mosaic(center,5.3f,enamel);
    } else if (b.site == Site::Mosque) {
        for (float side : {-1.f,1.f}) {
            const Vec p = center+Vec{9.7f*side,-14.44f};
            lawn(scene,p,13,4.39f,key);
            scene.place({Kind::Cypress,p,{1,0},key,1.15f});
        }
    }
}

} // namespace

void gardens(Scene& scene, const City& city) {
    for (int row = 0; row < blocks; ++row) {
        for (int col = 0; col < blocks; ++col) {
            const Vec center{grid(col)+pitch*.5f,grid(row)+pitch*.5f};
            if (!scene.visible(center,31)) continue;
            const int index = col+row*blocks;
            if (parkBlock(col,row)) {
                park(scene,center,districtAt(center),seed(col,row));
            } else if (city.blockBegin[index] < city.blockBegin[index+1]) {
                plaza(scene,center,city.buildings[city.blockBegin[index]]);
            }
        }
    }
}

} // namespace safira::streets
