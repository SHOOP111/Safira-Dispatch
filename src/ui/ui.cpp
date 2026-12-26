#include "safira/ui.hpp"
#include "safira/drive.hpp"
#include "safira/fleet.hpp"
#include "safira/guide.hpp"
#include "safira/portraits.hpp"
#include "safira/world.hpp"

#include <cstdio>
#include <utility>

namespace safira {
namespace art {
void wordmark(Vec origin, float scale);
}

namespace {

using Text = std::string_view;
constexpr Color ink{6,29,39,255}, deep{9,42,52,255}, teal{12,67,75,255};
constexpr Color brass{255,198,93,255}, coral{255,126,100,255}, mint{106,233,207,255};
constexpr Color cream{255,245,219,255}, cool{179,213,214,255}, shade{1,15,23,255};
constexpr Color lineColor{58,102,108,255}, paper{250,237,205,255};
Font face{};

Color alpha(Color color, unsigned char a) {
    color.a = a;
    return color;
}
Vector2 v2(Vec p) { return {p.x,p.y}; }
Rectangle rr(Rect r) { return {r.x,r.y,r.w,r.h}; }
Rect inset(Rect r, float n) { return {r.x+n,r.y+n,r.w-2*n,r.h-2*n}; }
void line(Vec a, Vec b, float w, Color c) {
    DrawLineEx(v2(a),v2(b),w,c);
}
void tri(Vec a, Vec b, Vec c, Color fill) {
    if (dot(right(b-a),c-a) > 0) std::swap(b,c);
    DrawTriangle(v2(a),v2(b),v2(c),fill);
}
void disk(Vec center, float radius, Color c) {
    DrawCircleV(v2(center),radius,c);
}
void ring(Vec center, float radius, float thickness, Color c) {
    DrawRing(v2(center),radius-thickness,radius,0,360,48,c);
}
void box(Rect bounds, Color c, float radius = 0) {
    if (radius <= 0) DrawRectangleRec(rr(bounds),c);
    else DrawRectangleRounded(rr(bounds),std::min(1.f,2*radius/std::min(bounds.w,bounds.h)),8,c);
}
void plate(Rect r, float radius = 11) {
    box({r.x+1,r.y+5,r.w,r.h},alpha(shade,94),radius);
    box(r,alpha(ink,242),radius);
    DrawRectangleRoundedLines(rr(inset(r,1)),2*radius/std::min(r.w,r.h),9,alpha(cool,52));
}
void diamond(Vec p, float r, Color c) {
    tri({p.x-r,p.y},{p.x,p.y-r},{p.x+r,p.y},c);
    tri({p.x-r,p.y},{p.x,p.y+r},{p.x+r,p.y},c);
}
void star(Vec p, float r, Color c) {
    for (int k = 0; k < 8; ++k) {
        const Vec d = direction(k*pi/4);
        const float tip = (k%2) ? .68f : 1.f;
        tri(p+right(d)*(.25f*r),p+d*(tip*r),p-right(d)*(.25f*r),c);
    }
}
void envelope(Vec p, float r, Color fg, Color bg) {
    box({p.x-r,p.y-r*.7f,2*r,1.4f*r},fg,2);
    line(p+Vec{-.96f,-.55f}*r,p+Vec{0,.19f}*r,1.9f,bg);
    line(p+Vec{.96f,-.55f}*r,p+Vec{0,.19f}*r,1.9f,bg);
}
void chevron(Vec p, float r, Color c) {
    line({p.x-r*.5f,p.y-r},{p.x+r*.5f,p.y+1},2.5f,c);
    line({p.x-r*.5f,p.y+r},{p.x+r*.5f,p.y-1},2.5f,c);
}

float width(Text s, float size, float spacing = .4f) {
    return MeasureTextEx(face,std::string(s).c_str(),size,spacing).x;
}
// y is the vertical center of a single line. Anchor is 0, .5 or 1.
void label(Text s, float x, float y, float size, Color c,
           float anchor = 0, float spacing = .4f, float maxWidth = 0) {
    if (s.empty()) return;
    const std::string str(s);
    if (anchor || maxWidth) {
        float w = MeasureTextEx(face,str.c_str(),size,spacing).x;
        if (maxWidth > 0 && w > maxWidth) {
            spacing *= maxWidth/w;
            size *= maxWidth/w;
            w = maxWidth;
        }
        x -= w*anchor;
    }
    DrawTextEx(face,str.c_str(),{std::round(x),std::round(y-.5f*size)},size,spacing,c);
}
std::vector<std::string> wrap(Text text, float size, float maxWidth) {
    std::vector<std::string> lines;
    std::string current;
    while (!text.empty()) {
        const auto split = text.find_first_of(" \n");
        const Text word = text.substr(0,split);
        if (!word.empty()) {
            if (!current.empty() && width(current + " " + std::string(word),size) > maxWidth) {
                lines.push_back(current);
                current.clear();
            }
            if (!current.empty()) current.push_back(' ');
            current += word;
        }
        if (split == Text::npos) break;
        if (text[split]=='\n') {
            lines.push_back(current);
            current.clear();
        }
        text.remove_prefix(split+1);
    }
    if (!current.empty()) lines.push_back(std::move(current));
    return lines;
}
void paragraph(Text text, float x, float y, float size, float step,
               float maxWidth, int maxLines, Color c, float anchor = 0) {
    auto lines = wrap(text,size,maxWidth);
    while (int(lines.size()) > maxLines && size>14) {
        lines = wrap(text,--size,maxWidth);
    }
    for (int i=0; i<std::min(maxLines,int(lines.size())); ++i) {
        label(lines[i],x,y+step*i,size,c,anchor,.4f,maxWidth);
    }
}

float keyWidth(Text key) { return std::max(26.f,width(key,15)+17); }
float keycap(Text key, float x, float y, Color color = cream) {
    const float w = keyWidth(key);
    box({x,y-11,w,25},alpha(color,110),5);
    box({x,y-11,w,22},color,5);
    label(key,x+.5f*w,y,15,ink,.5f);
    return x+w;
}
void shortcut(Text key, Text action, float x, float y) {
    const float edge = keycap(key,x,y);
    label(action,edge+9,y,17,cool);
}
void money(const Player& p, float edge, float y) {
    const std::string balance = "D" + std::to_string(p.money);
    const Vec coin{edge-width(balance,20)-17,y};
    disk(coin,9,brass);
    diamond(coin,4,deep);
    label(balance,edge,y,20,cream,1);
}
void toast(const UiState& ui, float y, float maxWidth = 440) {
    if (ui.toast.empty()) return;
    const auto lines = wrap(ui.toast,18,maxWidth-60);
    const float h = lines.size() > 1 ? 68.f : 47.f;
    const float w = std::min(maxWidth,width(ui.toast,18)+60);
    plate({640-w*.5f,y,w,h},12);
    star({640-w*.5f+25,y+h*.5f},10,mint);
    paragraph(ui.toast,640-w*.5f+44,y+23,18,22,w-55,2,cream);
}

// Rectangles shared by drawing and pointer input.
Rect titleRow(int i) { return {135,350.f+55*i,350,47}; }
Rect pauseRow(int i) { return {442,156.f+54*i,396,46}; }
Rect jobRow(int i) { return {177,127.f+53*i,926,49}; }
Rect replyRow(const UiState& ui, int i) {
    if (ui.talk.choices.empty()) return {866,612,238,46};
    return {176,612.f-52*(int(ui.talk.choices.size())-1-i),928,46};
}
void menuChoice(Rect row, Text text, bool active) {
    const auto center = row.center();
    box(row,active ? brass : alpha(teal,166),9);
    const Color fg = active ? ink : cream;
    if (active) {
        star({row.x+25,center.y},12,ink);
        chevron({row.x+row.w-25,center.y},6,ink);
    } else {
        diamond({row.x+25,center.y},4,mint);
    }
    label(text,row.x+49,center.y,22,fg,0,.4f,row.w-94);
}

void title(const UiState& ui) {
    DrawRectangleGradientH(0,0,448,720,ink,alpha(ink,224));
    DrawRectangleGradientH(448,0,340,720,alpha(ink,224),alpha(ink,0));
    DrawRectangleGradientV(0,579,1280,141,alpha(shade,0),alpha(shade,154));

    // The sign is suspended between two lines of brass and an eight-point seal.
    constexpr Vec seal{310,76};
    for (float side : {-1.f,1.f}) {
        line(seal+Vec{side*47,0},seal+Vec{side*175,0},1.4f,alpha(brass,170));
        diamond(seal+Vec{side*182,0},4,brass);
        diamond(seal+Vec{side*195,0},2,brass);
    }
    star(seal,46,alpha(brass,160));
    disk(seal,32,ink);
    ring(seal,33,1.5f,brass);
    ring(seal,27,1,alpha(brass,124));
    envelope(seal,16,brass,ink);
    disk({310,80},5.5f,ink);
    disk({310,80},3.5f,coral);

    art::wordmark({67,139},1.015f);
    label("DISPATCH",310,297,33,brass,.5f,13);
    for (float side : {-1.f,1.f}) {
        const Vec p{310+side*174,297};
        star(p,9+std::sin(ui.realSeconds*1.8f),brass);
        line({p.x+side*13,p.y},{p.x+side*57,p.y},1.4f,brass);
    }
    for (int i=0; i<int(ui.options.size()); ++i) {
        menuChoice(titleRow(i),ui.options[i],i==ui.selected);
    }
    if (ui.text.empty()) label("A CUP FOR THE ROAD",310,601,16,cool,.5f,2.75f);
    else paragraph(ui.text,310,594,18,23,466,2,cream,.5f);
    shortcut("Up / Down","Choose",153,668);
    shortcut("Enter","Select",346,668);
    toast(ui,30);
}
void pause(const UiState& ui) {
    plate({399,35,482,650},23);
    label("A CUP FOR THE ROAD",640,71,15,brass,.5f,3);
    label("Paused",640,111,42,cream,.5f);
    for (int i=0; i<int(ui.options.size()); ++i) {
        menuChoice(pauseRow(i),ui.options[i],i==ui.selected);
    }
    if (ui.toast.empty() && ui.text.empty()) {
        shortcut("G","Fleet",449,574);
        shortcut("I","City guide",556,574);
        shortcut("P","Photo mode",702,574);
    } else {
        paragraph(ui.toast.empty() ? ui.text : ui.toast,640,561,18,23,411,2,brass,.5f);
    }
    shortcut("Enter","Select",469,642);
    shortcut("Esc","Resume",674,642);
}

void help() {
    plate({112,44,1056,632},24);
    star({166,104},22,brass);
    label("How to play",206,100,40,cream);
    shortcut("Esc","Back",1025,104);
    line({151,149},{1129,149},1,lineColor);

    struct Entry { Text key, action; };
    constexpr Entry travel[]{
        {"WASD","Move or drive   /   arrow keys also work"},
        {"Shift","Run on foot"},
        {"F","Enter or leave a car"},
        {"Space","Handbrake"},
        {"H","Sound the horn"},
        {"E","Interact at a marked location"},
        {"Wheel","Zoom the camera"},
        {"Enter","Select or continue a conversation"}
    };
    constexpr Entry city[]{
        {"M","Open the city map"},
        {"Click","Pin a location on the map"},
        {"Right click","Remove your pin"},
        {"J","Open the dispatch board"},
        {"Tab","Read Layla's journal"},
        {"F5","Save your progress"},
        {"V   /   F11","Mute audio   /   toggle fullscreen"},
        {"Esc","Pause or go back"}
    };
    auto column = [](float x, Text caption, const auto& entries) {
        label(caption,x,191,16,mint,0,2);
        float y = 236;
        for (const Entry& e : entries) {
            keycap(e.key,x,y);
            label(e.action,x+109,y,18,cream,0,.4f,341);
            y += 44;
        }
    };
    column(157,"ON THE STREETS",travel);
    column(672,"CITY & MENUS",city);
    line({151,589},{1129,589},1,lineColor);
    star({167,632},10,brass);
    label("Follow the gold story marker.",191,631,19,cool);
    shortcut("G","Fleet",664,631);
    shortcut("I","City guide",813,631);
    shortcut("P","Photo mode",989,631);
}

void dialogue(const UiState& ui) {
    const Talk& t = ui.talk;
    toast(ui,29,640);
    const float top = replyRow(ui,0).y-199;
    plate({144,top,992,686-top},18);
    drawPortrait(t.speaker,{175,top+28,144,144});
    label(t.speaker,349,top+43,26,brass);
    line({350,top+68},{1102,top+68},1,lineColor);
    paragraph(t.text,350,top+93,22,27,751,4,cream);
    if (t.choices.empty()) {
        shortcut("Enter","Advance",182,635);
        menuChoice(replyRow(ui,0),"Continue",true);
    } else {
        for (int i=0; i<int(t.choices.size()); ++i) {
            menuChoice(replyRow(ui,i),t.choices[i],ui.selected==i);
        }
    }
}

void jobs(const UiState& ui, const Player& p) {
    plate({145,35,990,650},21);
    envelope({199,81},19,brass,ink);
    label("Dispatch board",238,78,37,cream);
    money(p,1090,81);
    for (int i=0; i<int(ui.jobs.size()); ++i) {
        const Rect r = jobRow(i);
        const auto& item = ui.jobs[i];
        const bool active = ui.selected == i;
        const Color accent = i<3 ? mint : i<7 ? brass : coral;
        box(r,active ? (item.enabled ? brass : cool) : deep,7);
        box({r.x,r.y+8,4,33},active ? ink : accent,2);
        const Color fg = active ? ink : item.enabled ? cream : cool;
        label("0"+std::to_string(i+1),r.x+28,r.center().y,18,active ? ink : accent,.5f);
        label(item.title,r.x+58,r.y+13,20,fg,0,.4f,809);
        label(item.detail,r.x+58,r.y+35,16,active ? deep : cool,0,.4f,809);
        if (item.enabled) chevron({r.x+r.w-21,r.center().y},6,fg);
        else line({r.x+r.w-28,r.center().y},{r.x+r.w-15,r.center().y},2,fg);
    }
    if (ui.toast.empty()) {
        shortcut("Up / Down","Browse",181,640);
        shortcut("Enter","Select",397,640);
        shortcut("Esc","Back",988,640);
    } else {
        toast(ui,607,872);
    }
}

// A small portrait in the margins of Layla's journal, drawn as layered shapes.
void portrait(Vec c) {
    constexpr Color scarf{11,174,169,255}, shadow{8,103,117,255};
    constexpr Color skin{189,116,77,255}, light{215,143,95,255}, feature{54,40,59,255};
    auto oval = [c](float x, float y, float w, float h, Color color) {
        DrawEllipse(int(c.x+x),int(c.y+y),w,h,color);
    };
    disk(c,91,ink);
    ring(c,88,2,brass);
    ring(c,82,1,alpha(brass,150));
    disk(c,77,teal);
    star(c+Vec{-55,-29},9,brass);
    star(c+Vec{57,-14},6,cream);
    star(c+Vec{46,-44},4,cream);
    oval(0,51,49,23,shadow);
    tri(c+Vec{-23,30},c+Vec{-47,52},c+Vec{-39,-2},shadow);
    tri(c+Vec{26,29},c+Vec{48,55},c+Vec{39,-9},scarf);
    line(c+Vec{30,35},c+Vec{-16,72},9,{106,55,30,255});
    line(c+Vec{32,36},c+Vec{-13,71},2,brass);
    oval(0,-10,41,51,scarf);
    oval(0,9,40,41,shadow);
    oval(2,-6,32,39,shadow);
    oval(2,-6,30,37,skin);
    oval(6,-8,25,35,light);
    // Fold across the forehead, then the two winds of the scarf under the chin.
    tri(c+Vec{-34,-7},c+Vec{12,-40},c+Vec{-25,-40},scarf);
    tri(c+Vec{-28,-38},c+Vec{13,-35},c+Vec{33,-23},scarf);
    tri(c+Vec{-39,11},c+Vec{32,26},c+Vec{8,49},scarf);
    tri(c+Vec{38,4},c+Vec{28,46},c+Vec{-26,56},scarf);
    line(c+Vec{-21,48},c+Vec{32,24},2,shadow);
    for (float x : {-8.f,17.f}) {
        oval(x,-6,3.2f,4,feature);
        disk(c+Vec{x+1,-7},1,cream);
        line(c+Vec{x-6,-14},c+Vec{x,-16},2.6f,feature);
        line(c+Vec{x,-16},c+Vec{x+6,-15},2.6f,feature);
    }
    line(c+Vec{6,-4},c+Vec{9,4},2,skin);
    line(c+Vec{9,4},c+Vec{4,5},2,skin);
    line(c+Vec{-1,13},c+Vec{5,15},2,feature);
    line(c+Vec{5,15},c+Vec{12,12},2,feature);
    disk(c+Vec{33,27},9,shadow);
    star(c+Vec{33,27},8,brass);
}

struct NoteLine { std::string text; bool first; };
constexpr int visibleLines = 14;
std::vector<NoteLine> noteLines(const UiState& ui) {
    std::vector<NoteLine> lines;
    for (const auto& entry : ui.journal) {
        if (!lines.empty()) lines.push_back({{},false});
        bool first = true;
        for (auto& s : wrap(entry,20,603)) {
            lines.push_back({std::move(s),first});
            first = false;
        }
    }
    return lines;
}

void journal(const UiState& ui, const Player& p) {
    plate({91,50,1098,620},20);
    box({425,67,748,587},paper,12);
    box({435,67,3,587},alpha(brass,180));
    portrait({259,199});
    label("Layla",259,330,41,cream,.5f);
    label("SAFIRA DISPATCH",259,373,15,brass,.5f,2.5f);
    line({145,407},{373,407},1,lineColor);
    label("Reputation",142,449,19,cool);
    label(std::to_string(p.reputation),370,449,20,mint,1);
    label("Balance",142,493,19,cool);
    money(p,370,493);
    shortcut("Esc","Back",147,596);

    label("A CUP FOR THE ROAD",486,108,14,teal,0,2.4f);
    label("Journal",485,146,38,ink);
    label(ui.heading,1115,151,20,teal,1,.4f,435);
    line({485,179},{1118,179},1,alpha(teal,90));
    const auto lines = noteLines(ui);
    const int count = int(lines.size());
    const int scroll = std::clamp(ui.scroll,0,std::max(0,count-visibleLines));
    for (int i=0; i<visibleLines && i+scroll<count; ++i) {
        const auto& row = lines[i+scroll];
        const float y = 214.f+27*i;
        if (row.first) star({491,y},8,teal);
        label(row.text,513,y,20,ink,0,.4f,603);
    }
    if (lines.empty()) label("Your notes will appear here.",490,218,20,teal);
    if (count > visibleLines) {
        const float h = 376.f*visibleLines/count;
        box({1137,200,5,376},alpha(teal,40),2);
        box({1137,200+376.f*scroll/count,5,h},teal,2);
        label("Wheel or arrow keys to scroll",485,614,17,teal);
    }
    line({485,591},{1118,591},1,alpha(teal,75));
    label("Newest entries first",1118,614,17,teal,1);
}

// North is up in the city, map and mini-map. Clip in virtual pixels so resizing
// the desktop window or scaling the game canvas cannot move the map boundary.
struct Chart {
    Rect area;
    Vec center;
    float scale;
    Vec point(Vec world) const { return area.center()+(world-center)*scale; }
    void block(Rect region, Color color) const {
        const Vec origin = point({region.x,region.y});
        const float l = std::max(origin.x,area.x), t = std::max(origin.y,area.y);
        const float r = std::min(origin.x+region.w*scale,area.x+area.w);
        const float b = std::min(origin.y+region.h*scale,area.y+area.h);
        if (r>l && b>t) box({l,t,r-l,b-t},color);
    }
    void segment(Vec a, Vec b, float weight, Color color) const {
        // Intersect the parameter range of the route segment with each axis.
        const Vec d = b-a;
        const Rect clip = inset(area,weight*.5f);
        float enter = 0, leave = 1;
        auto trim = [&](float v, float step, float lo, float span) {
            if (std::abs(step)<.0001f) return v>=lo && v<=lo+span;
            const float u = (lo-v)/step, w = (lo+span-v)/step;
            enter = std::max(enter,std::min(u,w));
            leave = std::min(leave,std::max(u,w));
            return enter<=leave;
        };
        if (!trim(a.x,d.x,clip.x,clip.w) || !trim(a.y,d.y,clip.y,clip.h)) return;
        if (lengthSq(d)>.0001f) line(a+d*enter,a+d*leave,weight,color);
        disk(a+d*leave,weight*.5f,color);
    }
};
Chart fullChart() {
    const auto r = mapRect();
    return {r,{extent/2,extent/2},r.w/extent};
}
Color routeColor(const UiState& ui) {
    return ui.customPin ? coral : ui.job.active ? mint : brass;
}
std::string remaining(const UiState& ui, const Player& p) {
    float total = 0;
    for (std::size_t i=1; i<ui.path.size(); ++i) total += distance(ui.path[i-1],ui.path[i]);
    if (total <= 0) total = distance(p.pos,ui.target.pos);
    return std::to_string(int(std::round(total)))+" m";
}
void playerMark(Vec v, Vec heading) {
    auto arrow = [v,heading](float r, Color c) {
        const Vec top = v+heading*r, tail = v-heading*(r*.42f);
        const Vec side = right(heading)*(.71f*r);
        tri(top,tail,tail+side-heading*.35f*r,c);
        tri(top,tail,tail-side-heading*.35f*r,c);
    };
    disk(v,14,alpha(shade,172));
    arrow(14,ink);
    arrow(10,cream);
}
void destinationMark(Vec v, Color c, float time) {
    disk(v,12,ink);
    ring(v,13+std::sin(time*3),1.7f,c);
    diamond(v,9,c);
    diamond(v,3,ink);
}
void roads(const Chart& chart, const City& city, const UiState& ui, bool small) {
    constexpr Color paved{77,128,133,255}, paving{32,75,81,255};
    constexpr Color sea{10,53,67,255};
    box(chart.area,sea);
    chart.block({0,0,extent,extent},paving);
    for (int y=0; y<3; ++y) {
        for (int x=0; x<3; ++x) {
            constexpr Color areas[]{
                {39,79,83,255}, {38,87,87,255}, {43,72,82,255},
                {46,86,85,255}, {39,92,96,255}, {52,83,83,255},
                {37,94,80,255}, {27,77,88,255}, {42,86,89,255}
            };
            chart.block({grid(x*4),grid(y*4),4*pitch,4*pitch},areas[3*y+x]);
        }
    }
    for (int y=0; y<blocks; ++y) {
        for (int x=0; x<blocks; ++x) {
            if (parkBlock(x,y)) chart.block({grid(x),grid(y),pitch,pitch},{47,119,95,255});
        }
    }
    for (int i=0; i<=blocks; ++i) {
        const float pos = grid(i)-roadWidth/2;
        const auto tint = i%4 ? paved : Color{99,151,152,255};
        chart.block({pos,margin-roadWidth/2,roadWidth,extent-2*margin+roadWidth},tint);
        chart.block({margin-roadWidth/2,pos,extent-2*margin+roadWidth,roadWidth},tint);
    }
    for (const Building& b : city.buildings) {
        const auto roof = b.site==Site::Count ? Color{21,58,65,255} : Color{181,127,70,255};
        chart.block(b.box,roof);
    }
    const Color c = routeColor(ui);
    const float w = small ? 4.f : 4.5f;
    for (float edge : {2.f,0.f}) {
        for (std::size_t i=1; i<ui.path.size(); ++i) {
            const Vec a = chart.point(ui.path[i-1]), b = chart.point(ui.path[i]);
            const float weight = w+edge*2;
            const auto fg = edge ? ink : c;
            chart.segment(a,b,weight,fg);
        }
    }
}

Rect placeRow(int i) {
    return {715.f+252*(i/12),178.f+30*(i%12),244,28};
}
Vec badge(const Place& place) {
    Vec p = fullChart().point(place.pos);
    // Leave the player's arrow visible between the two facing entrances.
    if (place.id == Site::Depot) p.y += 33;
    if (place.id == Site::Mosque) p.y -= 33;
    return p;
}
const Place* hoveredPlace(const City& city, Vec mouse) {
    for (const auto& place : city.places) {
        if (placeRow(int(place.id)).contains(mouse) || distance(mouse,badge(place))<12)
            return &place;
    }
    return nullptr;
}
void mapScreen(const City& city, const Player& p, const UiState& ui) {
    const auto map = fullChart();
    const bool browsing = ui.mapSelection>=0 && ui.mapSelection<int(city.places.size());
    const auto* hover = browsing ? &city.places[ui.mapSelection] : hoveredPlace(city,ui.mouse);
    plate(inset(map.area,-14),16);
    roads(map,city,ui,false);
    plate({685,48,552,624},16);
    label("City map",715,96,39,cream);
    shortcut("Esc","Back",1110,101);
    const auto cursor = mapPoint(ui.mouse);
    const Text district = districtName(hover ? hover->district : districtAt(cursor.value_or(p.pos)));
    label(hover ? hover->name : cursor ? "Map cursor" : "Layla",716,143,20,brass);
    label(district,1201,143,19,mint,1);
    line({717,164},{1205,164},1,lineColor);
    bool tagged = false;
    for (const auto& place : city.places) {
        const int i = int(place.id);
        const bool hot = &place == hover;
        const Rect row = placeRow(i);
        const Vec v = badge(place);
        const bool story = ui.story.active && distance(ui.story.pos,place.pos)<1;
        const bool job = ui.job.active && distance(ui.job.pos,place.pos)<1;
        const bool current = ui.target.active && distance(ui.target.pos,place.pos)<1;
        const bool pin = ui.customPin && current;
        if (current) {
            tagged = true;
            ring(v,18+std::sin(ui.realSeconds*3),2,routeColor(ui));
        }
        const Color accent = pin ? coral : job ? mint : story ? brass : cool;
        const std::string number = std::to_string(i+1);
        if (hot) box(row,cream,5);
        label(number,row.x+18,row.center().y,16,hot ? ink : accent,.5f);
        label(place.name,row.x+42,row.center().y,17,hot ? ink : accent,0,.4f,196);
        if (distance(v,map.point(place.pos))>1) line(map.point(place.pos),v,2,ink);
        disk(v,12,ink);
        if (hot || pin || story || job) {
            disk(v,10.5f,hot ? cream : accent);
            ring(v,15,1.5f,hot ? cream : accent);
        }
        const bool emphasized = hot || story || job || pin;
        label(number,v.x,v.y,15,emphasized ? ink : cream,.5f);
    }
    if (ui.job.active && ui.customPin) {
        const auto isJob = [&](const Place& place) { return distance(place.pos,ui.job.pos)<1; };
        if (std::none_of(city.places.begin(),city.places.end(),isJob)) {
            destinationMark(map.point(ui.job.pos),mint,ui.realSeconds);
        }
    }
    if (ui.target.active && !tagged) {
        destinationMark(map.point(ui.target.pos),routeColor(ui),ui.realSeconds);
    }
    playerMark(map.point(p.pos),direction(p.yaw));
    if (cursor && !hover) ring(ui.mouse,7,2,coral);
    line({717,552},{1205,552},1,lineColor);
    playerMark({732,582},{0,-1});
    label("Layla",752,582,17,cream);
    diamond({841,582},8,brass);
    label("Story",860,582,17,cream);
    diamond({951,582},8,mint);
    label("Job",969,582,17,cream);
    diamond({1046,582},8,coral);
    label("Map pin",1066,582,17,cream);
    shortcut("Arrows / D-pad","Browse",709,630);
    shortcut("Enter / Click","Pin",900,630);
    shortcut("Del / Right click","Clear",1045,630);
    disk({356,26},16,ink);
    label("N",356,26,17,cream,.5f);
    if (!ui.toast.empty() || ui.target.active) {
        const auto text = ui.toast.empty() ? ui.target.title+"   /   "+remaining(ui,p) : ui.toast;
        const float w = std::min(690.f,width(text,17)+36);
        plate({356-w*.5f,679,w,33});
        label(text,356,695,17,ui.toast.empty() ? routeColor(ui) : cream,.5f,.4f,w-30);
    }
}

void miniMap(const City& city, const Player& p, const UiState& ui) {
    constexpr Rect region{37,495,196,162};
    const float scale = p.car<0 ? 1.24f : .90f;
    const Chart chart{region,p.pos,scale};
    plate({29,487,212,208});
    roads(chart,city,ui,true);
    for (const auto& place : city.places) {
        const auto v = chart.point(place.pos);
        if (inset(region,4).contains(v)) {
            disk(v,3.7f,ink);
            disk(v,2.3f,cream);
        }
    }
    if (ui.target.active) {
        // Project an off-map destination onto the bezel along its true bearing.
        const Vec center = region.center();
        const Vec d = chart.point(ui.target.pos)-center;
        const float ratio = std::max({1.f,std::abs(d.x)/(region.w/2-15),std::abs(d.y)/(region.h/2-15)});
        destinationMark(center+d/ratio,routeColor(ui),ui.realSeconds);
    }
    playerMark(region.center(),direction(p.yaw));
    disk({54,512},11,ink);
    label("N",54,512,14,cream,.5f);
    label(districtName(districtAt(p.pos)),45,675,18,cream);
    label("M",218,675,15,brass,.5f);
}

void gauges(const Car& car, const Player& player) {
    const auto& spec = carSpec(car.model);
    const float speed = length(car.vel);
    const float cap = spec.topSpeed*(1+.06f*player.engine);
    const float health = 1-std::clamp(car.damage,0.f,1.f);
    plate({1009,563,242,132},15);
    label(spec.name,1031,589,20,mint);
    label("Damage",1119,589,15,cool);
    label(std::to_string(int(std::round(100*(1-health))))+"%",1230,589,16,
          health<.5f ? coral : cream,1);
    label(std::to_string(int(std::round(speed*3.6f))),1030,634,46,cream);
    label("km/h",1118,645,17,cool);
    if (dot(car.vel,direction(car.yaw)) < -.2f) label("R",1230,634,23,coral,1);
    else if (car.braking) label("BRAKE",1230,634,14,coral,1,1);
    for (int i=0; i<20; ++i) {
        const Color on = i<15 ? mint : i<18 ? brass : coral;
        box({1031.f+10*i,668,7,10},speed/cap > float(i)/20 ? on : lineColor,2);
    }
}

void conditionsBadge(const View& view, const Player& p) {
    plate({932,26,319,54});
    constexpr Vec sun{962,53};
    if (view.wet>.15f) {
        disk(sun+Vec{-6,-3},5,cool);
        disk(sun+Vec{1,-6},7,cool);
        disk(sun+Vec{7,-3},5,cool);
        for (float x : {-5.f,1.f,7.f}) line(sun+Vec{x,5},sun+Vec{x-2,10},2,mint);
    } else if (view.night>.5f) {
        disk(sun,10,cream);
        disk(sun+Vec{5,-4},9,ink);
        star(sun+Vec{8,-7},4,brass);
    } else {
        disk(sun,6,brass);
        for (int i=0; i<8; ++i) {
            const auto v = direction(i*pi/4);
            line(sun+v*9,sun+v*13,2,brass);
        }
    }
    const int minutes = int(std::fmod(990.f+view.seconds,1440.f));
    char time[12]{};
    std::snprintf(time,sizeof(time),"%02d:%02d",minutes/60,minutes%60);
    label(time,987,53,20,cream);
    line({1054,41},{1054,65},1,lineColor);
    star({1075,53},11,mint);
    label(std::to_string(p.reputation),1094,53,19,cream,0,.4f,40);
    money(p,1232,53);
}

void prompt(Text hint) {
    if (hint.empty()) return;
    Text key;
    if (hint.front()=='[') {
        if (const auto end = hint.find(']'); end != Text::npos) {
            key = hint.substr(1,end-1);
            hint.remove_prefix(end+1);
            while (!hint.empty() && hint.front()==' ') hint.remove_prefix(1);
        }
    }
    const float prefix = key.empty() ? 0 : keyWidth(key)+12;
    const float w = std::min(574.f,width(hint,20)+42+prefix);
    const float x = 640-w*.5f;
    plate({x,560,w,51},14);
    if (!key.empty()) keycap(key,x+21,585,brass);
    label(hint,x+21+prefix,585,20,cream,0,.4f,w-42-prefix);
}
void hud(const City& city, const Player& p, const std::vector<Car>& cars,
         const View& view, const UiState& ui) {
    const auto accent = routeColor(ui);
    const bool active = ui.target.active;
    const auto caption = ui.customPin ? "CITY MAP" : ui.job.active ? "DISPATCH" : ui.heading;
    plate({29,26,390,active ? 113.f : 82.f},13);
    if (ui.job.active && !ui.customPin) envelope({54,49},10,mint,ink);
    else star({54,49},12,accent);
    label(caption,75,49,16,accent,0,.8f,308);
    if (active) {
        label(ui.target.title,50,79,24,cream,0,.4f,264);
        label(remaining(ui,p),399,79,19,accent,1,.4f,72);
        label(ui.target.detail,50,110,17,cool,0,.4f,349);
        // An active job clock keeps running while navigating to a custom pin.
        if (ui.job.active && ui.customPin) {
            plate({29,149,390,47});
            envelope({54,172},10,mint,ink);
            label(ui.job.detail,76,172,17,mint,0,.4f,326);
        }
    } else {
        label("Explore Safira",50,80,23,cream);
    }
    conditionsBadge(view,p);
    miniMap(city,p,ui);
    if (p.car >= 0 && p.car<int(cars.size())) gauges(cars[p.car],p);
    prompt(ui.hint);
    plate({466,645,348,50},13);
    shortcut("M","Map",484,670);
    shortcut("J","Jobs",579,670);
    shortcut("Tab","Journal",674,670);
    toast(ui,29,412);
}

} // namespace

void loadUi() {
    std::string path = "assets/Outfit.ttf";
    if (!FileExists(path.c_str())) path = std::string(GetApplicationDirectory())+"/"+path;
    face = LoadFontEx(path.c_str(),56,nullptr,95);
    if (face.texture.id==0) face = GetFontDefault();
    if (face.texture.id != GetFontDefault().texture.id) {
        GenTextureMipmaps(&face.texture);
        SetTextureFilter(face.texture,TEXTURE_FILTER_TRILINEAR);
    }
}
void unloadUi() {
    if (face.texture.id && face.texture.id != GetFontDefault().texture.id) UnloadFont(face);
    face = {};
}
Font uiFont() { return face; }
Rect mapRect() { return {58,62,596,596}; }
std::optional<Vec> mapPoint(Vec mouse) {
    const Rect r = mapRect();
    if (!r.contains(mouse)) return std::nullopt;
    return (mouse-Vec{r.x,r.y})*(extent/r.w);
}
std::optional<Vec> mapPoint(const City& city, Vec mouse) {
    if (const Place* place = hoveredPlace(city,mouse)) return place->pos;
    return mapPoint(mouse);
}
int menuHit(const UiState& ui) {
    auto index = [&](int count, auto bounds) {
        for (int i=0; i<count; ++i) {
            if (bounds(i).contains(ui.mouse)) return i;
        }
        return -1;
    };
    switch (ui.screen) {
        case Screen::Title: return index(int(ui.options.size()),titleRow);
        case Screen::Pause: return index(int(ui.options.size()),pauseRow);
        case Screen::Jobs: return index(int(ui.jobs.size()),jobRow);
        case Screen::Dialogue: return index(std::max(1,int(ui.talk.choices.size())),
                                            [&](int i){return replyRow(ui,i);});
        default: return -1;
    }
}
int journalMaxScroll(const UiState& ui) {
    return std::max(0,int(noteLines(ui).size())-visibleLines);
}
void drawUi(const City& city, const Player& p, const std::vector<Car>& cars,
            const View& view, const UiState& ui) {
    if (ui.screen != Screen::Title && ui.screen != Screen::Play) {
        const unsigned char opacity = ui.screen==Screen::Dialogue ? 60 : 170;
        box({0,0,1280,720},alpha(shade,opacity));
    }
    switch (ui.screen) {
        case Screen::Title: title(ui); break;
        case Screen::Play: hud(city,p,cars,view,ui); break;
        case Screen::Pause: pause(ui); break;
        case Screen::Map: mapScreen(city,p,ui); break;
        case Screen::Journal: journal(ui,p); break;
        case Screen::Jobs: jobs(ui,p); break;
        case Screen::Dialogue: dialogue(ui); break;
        case Screen::Help: help(); break;
        case Screen::Fleet: drawFleet(cars,ui.selected,ui.realSeconds); break;
        case Screen::Guide: drawGuide(ui.selected,ui.realSeconds); break;
        case Screen::Photo: break; // Photo mode composites its own removable viewfinder.
    }
}

} // namespace safira
