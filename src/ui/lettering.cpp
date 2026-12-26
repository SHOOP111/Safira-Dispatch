#include "safira/base.hpp"
#include <raylib.h>

// A small vector alphabet for the sign on the title screen. The curves describe
// the centerline of a brush stroke, with a separate width at each end.
namespace safira::art {
namespace {

struct Brush {
    Vec start;
    float scale;
    Color paint;

    Vector2 page(Vec v) const {
        return {start.x + scale * (v.x + (100-v.y)*.095f), start.y + scale*v.y};
    }
    void triangle(Vec a, Vec b, Vec c) const {
        if (dot(right(b-a),c-a) > 0) std::swap(b,c);
        DrawTriangle(page(a), page(b), page(c), paint);
    }
    void quad(Vec a, Vec b, Vec c, Vec d) const {
        triangle(a,b,c);
        triangle(a,c,d);
    }
    void stroke(Vec a, Vec b, Vec c, Vec d, float w, float endWidth) const {
        Vec top{}, bottom{};
        constexpr int steps = 22;
        for (int i=0; i<=steps; ++i) {
            const float t = float(i)/steps, s = 1-t;
            const Vec p = a*(s*s*s) + b*(3*s*s*t) + c*(3*t*t*s) + d*(t*t*t);
            const Vec tangent = (b-a)*(s*s) + (c-b)*(2*s*t) + (d-c)*(t*t);
            const Vec edge = right(unit(tangent))*((w*s+endWidth*t)*.5f);
            if (i) quad(top, bottom, p-edge, p+edge);
            top = p+edge;
            bottom = p-edge;
        }
    }
    void pillar(float x) const {
        quad({x-9,2}, {x+9,2}, {x+9,98}, {x-9,98});
        quad({x-20,2}, {x+21,2}, {x+9,10}, {x-9,10});
        quad({x-9,91}, {x+9,91}, {x+21,98}, {x-20,98});
    }
    void peak(float x) const {
        quad({x+2,97}, {x+39,3}, {x+46,3}, {x+9,97});
        quad({x+33,7}, {x+47,-2}, {x+83,98}, {x+63,98});
        quad({x+17,68}, {x+60,60}, {x+62,68}, {x+16,72});
        triangle({x-7,98}, {x+10,87}, {x+20,98});
        triangle({x+52,98}, {x+76,87}, {x+94,98});
    }
    void print() const {
        // S
        stroke({77,26}, {69,0}, {23,-5}, {18,25}, 3,16);
        stroke({18,25}, {15,46}, {69,47}, {68,72}, 16,17);
        stroke({68,72}, {67,104}, {11,113}, {3,71}, 17,3);
        triangle({79,-3}, {79,32}, {60,8});
        triangle({1,66}, {22,94}, {1,102});

        peak(82);
        // F
        pillar(196);
        quad({194,2}, {250,2}, {243,10}, {194,8});
        triangle({219,5}, {250,2}, {252,29});
        quad({197,47}, {234,42}, {234,51}, {198,53});
        triangle({219,47}, {235,33}, {234,62});
        // I
        pillar(276);
        // R
        pillar(324);
        stroke({321,5}, {351,3}, {370,7}, {370,28}, 6,17);
        stroke({370,28}, {370,49}, {347,55}, {327,54}, 17,6);
        stroke({340,52}, {365,59}, {358,119}, {446,111}, 14,1);
        peak(387);

        // The brush lifts at the ends of both flourishes.
        stroke({-13,116}, {67,91}, {92,130}, {171,110}, 2,4);
        stroke({171,110}, {182,107}, {188,105}, {201,106}, 4,1);
    }
};

} // namespace

void wordmark(Vec origin, float scale) {
    Brush{origin+Vec{2,7}, scale, {3,22,29,255}}.print();
    Brush{origin+Vec{0,3}, scale, {176,107,46,255}}.print();
    Brush{origin, scale, {255,240,202,255}}.print();
}

} // namespace safira::art
