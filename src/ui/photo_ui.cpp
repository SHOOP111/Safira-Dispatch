#include "safira/photo_ui.hpp"
#include "safira/ui.hpp"

#include <cstdio>

namespace safira {
namespace {

constexpr Color ink{6,29,39,255}, glass{6,29,39,226}, cream{255,245,219,255};
constexpr Color gold{255,198,93,255}, mint{106,233,207,255}, cool{193,222,221,255};
constexpr float spacing = .45f;

void caption(const char* text, float x, float y, float size, float maxWidth, Color tint,
             float anchor = .5f) {
    const Font font = uiFont();
    const float w = MeasureTextEx(font,text,size,spacing).x;
    if (w<=0) return;
    const float scale = std::min(1.f,maxWidth/w);
    const Vector2 pos{std::round(x-w*scale*anchor),std::round(y-size*scale*.5f)};
    DrawTextEx(font,text,pos,size*scale,spacing*scale,tint);
}

void frame() {
    for (float dx : {-1.f,1.f}) {
        for (float dy : {-1.f,1.f}) {
            const float x = 640-dx*609, y = 360-dy*329;
            const Vector2 corner{x,y};
            const Vector2 horiz{x+dx*37,y}, vert{x,y+dy*37};
            for (float thickness : {4.f,1.8f}) {
                const Color c = thickness>2 ? Color{6,29,39,145} : cream;
                DrawLineEx(corner,horiz,thickness,c);
                DrawLineEx(corner,vert,thickness,c);
            }
        }
    }
}

void controls() {
    struct Control {
        const char* key;
        const char* action;
        float keyWidth, width;
        Color accent{cream};
    };
    constexpr Control keys[]{
        {"WASD","Orbit / tilt",65,188}, {"Arrows","Pan",73,144}, {"Wheel","Zoom",67,154},
        {"R","Reset",28,112}, {"C","Hide UI",28,128}, {"Enter","Photograph",58,198,gold},
        {"Esc","Back",42,102}
    };
    float total = 0;
    for (const auto& item : keys) total+=item.width;
    float x = 640-total*.5f;
    DrawRectangleRounded({x-20,639,total+40,51},.37f,8,glass);
    for (const auto& item : keys) {
        DrawRectangleRounded({x,653,item.keyWidth,24},.39f,6,item.accent);
        caption(item.key,x+item.keyWidth*.5f,665,16,item.keyWidth-7,ink);
        const float w = item.width-item.keyWidth-24;
        caption(item.action,x+item.keyWidth+9,665,17,w,cool,0);
        x+=item.width;
    }
}

} // namespace

void drawPhotoUI(const View& view, const std::string& toast) {
    frame();
    controls();
    const int minutes = int(std::fmod(990.f+view.seconds,1440.f));
    char clock[12]{};
    std::snprintf(clock,sizeof(clock),"%02d:%02d",minutes/60,minutes%60);
    const std::string district(districtName(districtAt(view.focus)));
    const float width = std::min(170.f,MeasureTextEx(uiFont(),district.c_str(),19,spacing).x);
    DrawRectangleRounded({57,51,width+153,42},.4f,8,glass);
    DrawRectangleRounded({72,64,24,17},.28f,5,gold);
    DrawRectangleRounded({78,61,12,5},.35f,4,gold);
    DrawCircle(84,72,6,ink);
    DrawCircle(84,72,3,gold);
    caption(district.c_str(),110+width*.5f,72,19,width,cream);
    DrawLineEx({126+width,62},{126+width,82},1,{115,164,167,170});
    caption(clock,168+width,72,18,61,mint);

    if (!toast.empty()) {
        const float w = std::min(856.f,MeasureTextEx(uiFont(),toast.c_str(),18,spacing).x+48);
        DrawRectangleRounded({640-w*.5f,575,w,44},.38f,8,glass);
        caption(toast.c_str(),640,597,18,w-40,cream);
    }
}

} // namespace safira
