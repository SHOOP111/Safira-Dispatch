#include "display.hpp"
#include "game.hpp"
#include "safira/guide.hpp"

#include <chrono>
#include <iostream>
#include <stdexcept>

namespace safira {
namespace {
void require(bool ok,const char* what) {
    if (!ok) throw std::runtime_error(what);
}

void tour(Display& display,const std::filesystem::path& output) {
    namespace fs = std::filesystem;
    fs::create_directories(output);
    const auto unique = std::chrono::steady_clock::now().time_since_epoch().count();
    const auto file = output/("tour-"+std::to_string(unique)+".sav");
    Game game(file,false);
    auto& s = game.session;
    auto& ui = game.ui;
    auto& r = s.run;
    auto step = [&](Input input = {}) { game.frame(input,tick); };
    auto shot = [&](std::string name, bool scenic = false) {
        std::cout << "Capturing " << name << std::endl;
        display.render(game,scenic);
        display.present();
        require(display.capture(output/(name+".png"),true),"blank framebuffer or image export failure");
    };
    const Input accept{.accept=true}, back{.back=true};
    step();
    require(ui.screen==Screen::Title && ui.options.size()==3,"expected a clean title");
    shot("01-title");
    step({.vertical=1});
    step(accept);
    require(ui.screen==Screen::Help,"title help");
    shot("02-controls");
    step(back);
    step({.mouse={232,370},.click=true});
    step();
    require(ui.screen==Screen::Play && loadRun(file).has_value(),"new story and first save");
    shot("03-depot");
    step({.interact=true});
    require(ui.screen==Screen::Dialogue && ui.talk.speaker=="Nabil","depot conversation");
    shot("04-nabil");
    step(accept);
    step(back);
    require(ui.screen==Screen::Pause,"pause during dialogue");
    step({.mouse={510,276},.click=true});
    require(ui.screen==Screen::Pause && !r.jobs.active(),"conversation blocks dispatch work");
    step({.mouse={510,493},.click=true});
    require(ui.screen==Screen::Title,"save then return to title");
    step(accept);
    require(ui.screen==Screen::Dialogue && ui.talk.speaker=="Layla","continue mid-conversation");
    for (int i=0;i<3;++i) step(accept);
    require(ui.talk.choices.size()==2,"first decision");
    shot("05-decision");
    step(accept);
    require(ui.screen==Screen::Play && r.story.stage==1 && ui.path.size()>=2,"new story route");
    step({.journal=true});
    shot("06-journal");
    step(back);
    step({.map=true});
    require(ui.screen==Screen::Map,"map open");
    shot("07-map");
    step({.mouse={310,275},.click=true});
    require(r.pin && ui.target.guidance==Guidance::Pin,"map interaction");
    step({.clearPin=true});
    require(!r.pin,"remove pin");
    step({.vertical=1});
    step({.horizontal=1});
    step(accept);
    require(r.pin && distance(*r.pin,s.city.places[12].pos)<.1f,"keyboard landmark selection");
    step({.clearPin=true});
    step(back);
    step({.fleet=true});
    step({.horizontal=-1,.fleet=true});
    require(ui.screen==Screen::Fleet && ui.selected==int(Model::Count)-1,"fleet navigation");
    shot("08-fleet");
    step(back);
    step({.guide=true});
    for (int i=0;i<guideCount();++i) {
        require(ui.screen==Screen::Guide && ui.selected==i,"city guide navigation");
        shot("09-guide-"+std::to_string(i));
        step({.horizontal=1,.guide=true});
    }
    step(back);
    step({.board=true});
    shot("10-dispatch");
    step(accept);
    require(r.jobs.active() && ui.screen==Screen::Play,"contract accepted");
    step({.controls={.enter=true}});
    require(r.player.car==0,"enter compact");
    step({.interact=true});
    require(r.jobs.car==0 && r.jobs.step==1,"collect passenger");
    auto start = r.player.pos;
    for (int i=0;i<75;++i) step({.controls={.move={i<18 ? -.32f : i<36 ? .32f : 0.f,-1}}});
    require(distance(r.player.pos,start)>1,"car advanced");
    step({.save=true});
    auto saved = loadRun(file);
    require(saved && saved->jobs.car==0 && saved->player.car==0 && saved->ticks==r.ticks,"save moving car");
    shot("11-driving");
    step({.photo=true});
    require(ui.screen==Screen::Photo,"photo controls");
    shot("12-photo");
    step(accept);
    display.render(game);
    require(fs::is_directory(game.album()) && !fs::is_empty(game.album()),"export photograph");
    step(back);
    step(back);
    require(ui.screen==Screen::Pause,"pause game");
    shot("13-pause");
    step(back);
    // Move the clock to exercise the same lighting and road conditions as
    // the real-time cycle, without waiting an entire game day on a runner.
    r.ticks = 260*60;
    for (int i=0;i<32;++i) step({.controls={.move={0,-1}}});
    require(game.view.night>.9f && game.view.wet>.5f,"night storm");
    shot("14-rain");
    auto postcard = [&](std::string name,Vec focus,float width,float seconds,float azimuth,float height) {
        const Weather weather = conditions(seconds);
        const float arm = width/(2*(16.f/9)*std::tan(35*pi/360));
        const float elevation = 51*pi/180;
        const float span = arm*std::cos(elevation);
        auto& v = game.view;
        v.focus = focus;
        v.seconds = seconds;
        v.night = weather.night;
        v.wet = weather.wet;
        v.radius = width*1.15f;
        v.cutaway = false;
        v.camera = {{focus.x+span*std::sin(azimuth),height+arm*std::sin(elevation),
                     focus.y+span*std::cos(azimuth)}, {focus.x,height,focus.y}, {0,1,0},35,CAMERA_PERSPECTIVE};
        shot(std::move(name),true);
    };
    postcard("15-mosque",{326,334},78,41,.28f,4);
    postcard("16-souk",{544,379},65,35,-.34f,2);
    postcard("17-lighthouse",{662,667},82,470,.3f,3);
    postcard("18-pier",{326,705},88,15,.18f,1);
    postcard("19-fountain",{382,343},60,45,-.5f,1);
    require(game.close(),"closing save");
    fs::remove(file);
}
} // namespace

int showcase(Display& display,const std::filesystem::path& output) {
    try {
        tour(display,output);
        std::cout << "Safira desktop smoke test passed\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "Desktop smoke test failed: " << error.what() << '\n';
        return 1;
    }
}
} // namespace safira
