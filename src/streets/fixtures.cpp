#include "paint.hpp"

namespace safira::streets {
namespace {

constexpr Color bark{155, 98, 61, 255};
constexpr Color dateGreen{61, 147, 101, 255};
constexpr Color olive{119, 165, 78, 255};
constexpr Color juniper{45, 114, 95, 255};
constexpr Color lamps[] = {{255, 60, 47, 255}, {255, 186, 35, 255}, {57, 243, 155, 255}};

// Reduce a crown only when it crosses the line of sight to the courier.
float clearance(const View& view, Vec p, float height) {
    if (!view.cutaway || view.camera.position.y < height+2) return 1;
    const Vec eye{view.camera.position.x,view.camera.position.z};
    const Vec ray = view.player+(eye-view.player)*((height-.8f)/(view.camera.position.y-.8f));
    return std::clamp((distance(p,ray)-.65f)*.45f,0.f,1.f);
}

void frond(Vec root, float y, Vec extent2, float rise, float drop, Color tint, bool fine) {
    const Vec v = right(extent2);
    const Vector3 a = xyz(root,y);
    const Vector3 b = xyz(root+extent2*.47f,y+rise);
    const Vector3 t = xyz(root+extent2,y-drop);
    for (float side : {-1.f,1.f}) {
        const Color hue = tone(tint,1.f+side*.111f);
        const Vec edge = root+extent2*.51f+v*(side*.164f);
        const Vector3 q = xyz(edge,y+rise*.52f);
        tri(a,b,q,hue);
        if (fine) {
            // A stagger in the tips gives each leaf a split, feathered edge.
            const Vector3 c = xyz(root+extent2*.75f,y+rise*.64f-drop*.3f);
            const Vector3 s = xyz(root+extent2*.835f+v*(side*.089f),y-drop*.62f);
            tri(q,b,c,hue);
            tri(c,s,t,tone(hue,.88f));
            tri(q,c,xyz(edge+extent2*.24f,y-drop*.47f),tone(hue,.93f));
        } else tri(q,b,t,hue);
    }
}

void palm(const Scene& scene, const Prop& item, bool fine) {
    const Vec p = item.p;
    const float s = item.scale;
    const float height = 4.25f*s;
    const Vec axis = radial(item.key%16,16);
    const Vec crown = p+axis*(.32f*s);
    const Vec mid = p+axis*(.21f*s);
    taper(p,mid,.215f*s,.135f*s,0,height*.55f,bark,6,false);
    taper(mid,crown,.135f*s,.194f*s,height*.55f,height,bark,6,false);
    if (fine) {
        for (int i = 1; i <= 6; ++i) {
            const float t = i/7.f;
            const float r = (.162f+.076f*std::abs(t-.5f))*s;
            drum(p+axis*(.35f*s*t),r,r+.028f,height*t,height*t+.093f,tone(bark,1.35f),6);
        }
    }
    const float open = clearance(scene.v,crown,height);
    if (open < .08f) return;
    const float sway = .13f*std::sin(scene.v.realSeconds*1.5f+random01(item.key)*16.f);
    const int arms = fine ? 8 : 6;
    const Color leaf = blend(dateGreen,olive,.32f*random01(item.key));
    for (int i = 0; i < arms; ++i) {
        const Vec d = radial(i,arms);
        const Vec u = axis*d.x+right(axis)*d.y;
        const float a = random01(item.key+i*787u);
        const float span = (2.07f+a*.52f)*s*open;
        const Vec blade = u*span+Vec{sway,.026f}*s;
        frond(crown,height,blade,(.45f+.42f*a)*s,(.89f-.48f*a-sway)*s,
              tone(leaf,.74f+.04f*(i%4)+.24f*a),fine);
    }
    for (int i = 0; i < 4; ++i) {
        const Vec d = radial(i*2+1,8);
        const Vec u = axis*d.x+right(axis)*d.y;
        frond(crown,height,(u*1.35f+Vec{sway,.04f})*(s*open),1.09f*s,-.54f*s,
              blend(leaf,olive,.71f),false);
    }
    if (fine) {
        for (int i = 0; i < 3; ++i) {
            const Vec q = crown+.16f*radial(i,3);
            drum(q,.069f,.14f,height-.33f,height-.04f,brass,5);
        }
    }
}

void citrus(const Scene& scene, const Prop& item, bool fine) {
    const Vec p = item.p;
    const float s = item.scale;
    const float open = clearance(scene.v,p,2.48f*s);
    drum(p,.18f,.091f,0,1.96f*s,bark,6);
    if (open < .1f) return;
    const float r = open*s;
    const Color leaf = blend(juniper,olive,.29f+.37f*random01(item.key));
    drum(p,.52f*r,1.62f*r,1.52f*s,2.43f*s,tone(leaf,.92f));
    drum(p,1.62f*r,.91f*r,2.43f*s,3.29f*s,leaf);
    drum(p,.99f*r,.49f*r,3.28f*s,3.62f*s,tone(leaf,1.16f),6);
    if (!fine) return;
    for (int i = 0; i < 6; ++i) {
        const Vec u = radial(i*2+static_cast<int>(item.key%2),12);
        const float t = random01(item.key+239u*i);
        const float y = (2.55f+t*.38f)*s;
        const Vec q = p+u*(1.27f*r);
        drum(q,.46f*r,.31f*r,y-.43f*s,y+.27f*s,tone(leaf,.94f+.24f*t),5);
        drum(q+u*.36f*r,.11f,.125f,y+.025f,y+.24f,brass,5);
        drum(q,.09f,.09f,y+.27f*s,y+.44f*s,{255,137,37,255},5);
    }
}

void cypress(const Scene& scene, const Prop& item) {
    const Vec p = item.p;
    const float s = item.scale;
    const float r = clearance(scene.v,p,3.3f*s)*s;
    drum(p,.15f,.114f,0,.98f*s,bark,6);
    if (r < .09f) return;
    const Color tint = blend(juniper,dateGreen,random01(item.key)*.5f);
    drum(p,.52f*r,.91f*r,.74f*s,1.68f*s,tint,6);
    drum(p,.91f*r,.56f*r,1.68f*s,3.63f*s,tone(tint,1.04f),6);
    const Vec tip = p+Vec{.12f*s,0};
    taper(p,tip,.62f*r,0,3.46f*s,5.31f*s,tone(tint,1.15f),6);
}

void pot(const Prop& item, bool fine) {
    const Vec p = item.p;
    drum(p,.275f,.436f,0,.58f,clay);
    drum(p,.47f,.46f,.54f,.66f,bone);
    drum(p,.43f,.32f,.66f,.96f,juniper,6);
    if (!fine) return;
    for (int i = 0; i < 6; ++i) {
        const Vec u = radial(i,6);
        const Vec q = p+.31f*u;
        const Color c = (i+item.key)%3 ? Color{230,74,99,255} : brass;
        drum(q,.11f,.155f,.83f,.976f,c,5);
        frond(p,.77f,.61f*u,.19f,.23f,olive,false);
    }
}

void bench(const Prop& item) {
    const Frame f{item.p,item.axis};
    for (float x : {-.75f,.75f}) {
        box(f(x,0),.115f,.58f,0,.43f,iron,f.x);
        box(f(x,-.29f),.105f,.09f,.43f,.995f,iron,f.x);
    }
    for (int i = -1; i <= 1; ++i) {
        box(f(0,i*.201f),2.06f,.179f,.425f,.512f,bark,f.x);
    }
    box(f(0,-.284f),2.06f,.099f,.703f,.937f,item.accent,f.x);
    box(f(0,-.284f),2.09f,.126f,.937f,.991f,bark,f.x);
}

void fruitCart(const Prop& item, bool fine) {
    const Frame f{item.p,item.axis};
    const Color cloth = (item.key%2) ? enamel : clay;
    constexpr Color crop[] = {{250,151,39,255},{207,60,66,255},{186,205,66,255}};
    box(f.p,2.53f,.88f,.42f,.77f,bark,f.x);
    box(f.p,2.62f,.94f,.77f,.87f,brass,f.x);
    // Keep the open half of the counter visible from above.
    for (int i = 0; i < 2; ++i) {
        const Vec p = f(.12f+i*.72f,0);
        const Color fruit = crop[(item.key+i)%3];
        box(p,.697f,.81f,.87f,.991f,bark,f.x);
        box(p,.604f,.71f,.991f,1.063f,fruit,f.x);
        if (!fine) continue;
        for (int j = 0; j < 6; ++j) {
            const Vec q = f(-.051f+i*.72f+(j%2)*.326f,(j/2-1)*.209f);
            drum(q,.129f,.084f,1.061f,1.19f,tone(fruit,1.19f),5);
        }
    }
    for (float side : {-1.f,1.f}) {
        box(f(-.83f,side*.373f),.073f,.069f,.86f,2.11f,iron,f.x);
        box(f(.95f,side*.331f),.13f,.11f,.03f,.43f,iron,f.x);
        box(f(1.55f,side*.331f),.74f,.088f,.56f,.65f,bark,f.x);
        const Vec hub = f(-.71f,side*.465f);
        for (int i = 0; i < 8; ++i) {
            const Vec a = radial(i,8), b = radial(i+1,8);
            tri(xyz(hub,.347f),xyz(hub+f.x*(a.x*.334f),.347f+a.y*.334f),
                xyz(hub+f.x*(b.x*.334f),.347f+b.y*.334f),i%2 ? iron : bark);
        }
    }
    const Vec peak = f(-.83f,0);
    for (int i = 0; i < 12; ++i) {
        const Color c = i%2 ? bone : cloth;
        const Vec a = peak+.737f*radial(i,12), b = peak+.737f*radial(i+1,12);
        tri(xyz(peak,2.43f),xyz(a,2.117f),xyz(b,2.117f),c);
        wall(a,b,1.951f,2.117f,tone(c,.84f));
    }
    drum(peak,.083f,0,2.43f,2.59f,brass,6);
}

void bicycle(const Prop& item, bool fine) {
    const Frame f{item.p,item.axis};
    // Wheels lie in the vertical plane of the frame. Give the rubber real
    // width so the tires still read in steep, overhead photos.
    const auto at = [&f](Vec p, float z = 0) { return xyz(f(p.x,z),p.y); };
    const auto tube = [&at](Vec a, Vec b, float w, Color c) {
        const Vec v = right(unit(b-a))*w;
        quad(at(a-v),at(a+v),at(b+v),at(b-v),c);
        quad(at(a,-w),at(a,w),at(b,w),at(b,-w),c);
    };
    constexpr Vec rear{-.61f,.39f}, front{.61f,.39f}, gear{-.11f,.35f};
    constexpr Vec stem{.48f,.94f}, saddle{-.27f,.91f};
    for (const Vec hub : {rear,front}) {
        const int edges = fine ? 16 : 8;
        for (int i = 0; i < edges; ++i) {
            const Vec a = radial(i,edges), b = radial(i+1,edges);
            const Vec p = hub+a*.35f, q = hub+b*.35f;
            quad(at(p,-.045f),at(q,-.045f),at(q,.045f),at(p,.045f),iron);
            quad(at(p),at(q),at(hub+b*.281f),at(hub+a*.281f),iron);
            if (fine && i%2 == 0) tube(hub,hub+a*.299f,.009f,brass);
        }
    }
    tube(rear,gear,.037f,enamel);
    tube(rear,saddle,.036f,enamel);
    tube(saddle,gear,.038f,clay);
    tube(saddle,stem,.04f,clay);
    tube(gear,stem,.037f,enamel);
    tube(front,stem,.036f,enamel);
    tube(stem,{.46f,1.16f},.035f,iron);
    box(f(.46f,0),.078f,.59f,1.13f,1.21f,iron,f.x);
    box(f(-.27f,0),.29f,.19f,.929f,1.02f,bark,f.x);
    box(f(-.69f,0),.46f,.46f,.764f,.852f,enamel,f.x);
    box(f(-.69f,0),.41f,.4f,.852f,1.23f,brass,f.x);
    box(f(-.69f,0),.093f,.416f,.854f,1.244f,bone,f.x);
}

void lantern(const Scene& scene, const Prop& item, bool fine) {
    const Vec p = item.p;
    drum(p,.27f,.193f,0,.46f,iron,6);
    drum(p,.103f,.074f,.46f,3.44f,iron,6);
    if (fine) {
        drum(p,.203f,.179f,.46f,.59f,brass,6);
        drum(p,.126f,.125f,2.77f,2.86f,brass,6);
        const Frame f{p,item.axis};
        box(p,1.03f,.084f,2.66f,2.734f,brass,f.x);
        for (float side : {-1.f,1.f}) {
            box(f(.33f*side,0),.36f,.057f,1.86f,2.66f,item.accent,f.x);
            box(f(.33f*side,0),.37f,.068f,1.84f,1.92f,brass,f.x);
        }
    }
    const Color light = blend({246,179,78,255},{255,246,152,255},scene.v.night);
    drum(p,.12f,.271f,3.32f,3.5f,brass,6);
    drum(p,.232f,.312f,3.50f,3.98f,light,6);
    drum(p,.421f,.084f,3.98f,4.23f,enamel,6);
    drum(p,.075f,0,4.23f,4.41f,brass,5);
    if (scene.v.night > .04f) {
        glow(p,1.18f,1.18f,3.83f,opacity({255,191,63,255},121*scene.v.night));
    }
}

void trafficLight(const Prop& item) {
    // The top repeaters keep the state legible when looking down on a junction.
    const Frame f{item.p,item.axis};
    drum(f.p,.196f,.14f,0,.32f,iron,6);
    drum(f.p,.09f,.068f,.32f,2.86f,brass,6);
    box(f.p,.50f,1.256f,2.82f,3.33f,iron,f.x);
    box(f.p,.56f,1.36f,3.31f,3.4f,tone(iron,.7f),f.x);
    for (unsigned i = 0; i < 3; ++i) {
        const float across = (static_cast<float>(i)-1)*.413f;
        const Color c = (item.key == i) ? lamps[i] : tone(lamps[i],.29f);
        const Vec p = f(0,across);
        drum(p,.178f,.158f,3.4f,3.434f,c,8);
        box(f(.267f,across),.096f,.257f,2.951f,3.223f,c,f.x);
        if (item.key == i) {
            disc(p,.083f,.083f,3.445f,blend(c,bone,.58f),8);
            glow(p,.47f,.47f,3.455f,opacity(c,125));
        }
    }
}

void fountain(const Scene& scene, Vec p) {
    // The bottom octagon stays inside the 7 by 6 m collision footprint.
    constexpr Color turquoise{52,185,180,255};
    drum(p,3.f,2.93f,.035f,.19f,bone);
    drum(p,2.83f,2.77f,.19f,.42f,enamel);
    drum(p,2.83f,2.83f,.42f,.55f,bone);
    disc(p,2.49f,2.49f,.563f,turquoise,8);
    ring(p,2.65f,2.51f,.572f,brass,8);
    const float t = scene.v.realSeconds;
    for (int i = 0; i < 8; ++i) {
        const Vec u = radial(i,8);
        const Vec hit = p+1.68f*u;
        const float ripple = .235f+.115f*std::sin(t*5+i);
        ring(hit,ripple,ripple-.044f,.584f,opacity(bone,199),8);
        Vec last = p+.76f*u;
        float y = 1.54f;
        for (int j = 1; j <= 5; ++j) {
            const float k = j*.2f;
            const Vec next = p+(.76f+.92f*k)*u;
            const float nextY = 1.54f+.24f*k-1.2f*k*k;
            const Vec side = right(u)*.045f;
            quad(xyz(last-side,y),xyz(last+side,y),xyz(next+side,nextY),xyz(next-side,nextY),
                 blend(turquoise,bone,.56f+.28f*std::sin(j*2.f-9.f*t)));
            y = nextY;
            last = next;
        }
        const Vec q = p+2.66f*radial(i*2+1,16)*.924f;
        disc(q,.11f,.11f,.586f,clay,8);
    }
    drum(p,.65f,.37f,.56f,1.18f,bone);
    drum(p,.32f,.99f,1.16f,1.46f,enamel);
    drum(p,1.023f,1.053f,1.46f,1.53f,brass);
    disc(p,.94f,.94f,1.548f,turquoise);
    drum(p,.283f,.127f,1.54f,1.92f,bone);
    drum(p,.139f,.064f,1.92f,2.25f+.085f*std::sin(t*5),{175,241,224,255});
}

} // namespace

void propShadows(const Scene& scene) {
    for (const auto& item : scene.props) {
        const Vec p = item.p;
        const float s = item.scale;
        const auto shade = scene.shadow();
        const auto cast = [&](float height, float w) {
            stroke(p,p+sunCast*(s*height),w,.043f,shade);
        };
        switch (item.kind) {
        case Kind::Palm:
        case Kind::Cypress:
        case Kind::Orange: {
            const bool palmTree = item.kind == Kind::Palm;
            const bool needle = item.kind == Kind::Cypress;
            const float height = palmTree ? 4.25f : 2.52f;
            const Vec q = p+sunCast*(s*height);
            if (p.x > 0 && p.x < extent && p.y > 0 && p.y < extent) {
                disc(p,.47f,.47f,.04f,{155,103,73,255},8);
                ring(p,.5f,.388f,.041f,bone,8);
            }
            cast(height,.27f);
            if (palmTree) {
                for (int i = 0; i < 8; ++i) {
                    const Vec u = radial(i,8)*s;
                    flat(q,q+u-right(u)*.304f,q+u*2.18f,q+u+right(u)*.31f,.043f,shade);
                }
            } else {
                disc(q,(needle ? 1.16f : 1.72f)*s,(needle ? .82f : 1.55f)*s,.043f,shade);
            }
            break;
        }
        case Kind::Lantern: {
            cast(3.68f,.15f);
            disc(p+sunCast*3.7f,.43f,.36f,.044f,shade,8);
            const float night = scene.v.night;
            if (night > .02f) {
                const Vec q = p-right(item.axis)*.71f;
                glow(q,5.8f,5.8f,.044f,opacity(brass,135*night));
                glow(q,3.1f,3.1f,.045f,opacity(bone,117*night));
                glow(q,.53f,4.f,.045f,opacity(bone,94*night*scene.v.wet));
            }
            break;
        }
        case Kind::Signal:
            cast(3.12f,.159f);
            patch(p+sunCast*3.16f,.64f,1.28f,.043f,shade,item.axis);
            if (scene.v.wet > .04f) {
                glow(p+item.axis*1.2f+right(item.axis),.61f,2.48f,.045f,opacity(lamps[item.key],109*scene.v.wet));
            }
            break;
        case Kind::FlowerPot:
            disc(p+sunCast*.76f,.54f,.46f,.043f,shade,8);
            break;
        case Kind::Bench:
            patch(p+sunCast*.59f,2.16f,.79f,.043f,shade,item.axis);
            break;
        case Kind::FruitCart:
            patch(p+sunCast*.68f,2.67f,1.04f,.043f,shade,item.axis);
            disc(p-.83f*item.axis+sunCast*2.16f,.74f,.74f,.043f,shade);
            break;
        case Kind::Bicycle:
            patch(p+sunCast*.55f,1.97f,.33f,.043f,shade,item.axis);
            patch(p-.69f*item.axis+sunCast, .48f,.46f,.043f,shade,item.axis);
            break;
        case Kind::Fountain:
            disc(p+sunCast*.63f,3.15f,3.08f,.043f,shade,8);
            break;
        }
    }
}

void props(const Scene& scene) {
    for (const auto& item : scene.props) {
        const bool fine = scene.close(item.p);
        switch (item.kind) {
        case Kind::Palm: palm(scene,item,fine); break;
        case Kind::Cypress: cypress(scene,item); break;
        case Kind::Orange: citrus(scene,item,fine); break;
        case Kind::FlowerPot: pot(item,fine); break;
        case Kind::Bench: bench(item); break;
        case Kind::FruitCart: fruitCart(item,fine); break;
        case Kind::Bicycle: bicycle(item,fine); break;
        case Kind::Lantern: lantern(scene,item,fine); break;
        case Kind::Signal: trafficLight(item); break;
        case Kind::Fountain: fountain(scene,item.p); break;
        }
    }
}

} // namespace safira::streets
