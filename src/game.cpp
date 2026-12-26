#include "game.hpp"
#include "safira/fleet.hpp"
#include "safira/guide.hpp"

#include <utility>

namespace safira {

Game::Game(std::filesystem::path file, bool sound) : file_(std::move(file)), saved_(loadRun(file_)) {
    std::error_code ec;
    filePresent_ = std::filesystem::exists(file_,ec);
    audio_.init(sound);
    setScreen(Screen::Title);
    prepareUi();
    if (!saved_ && filePresent_) ui.text = "Save unreadable. New story will ask before replacing it.";
}

void Game::notify(std::string message, Cue cue) {
    ui.toast = std::move(message);
    expires_ = now_ + 3.4f;
    if (!muted_) audio_.play(cue);
}

bool Game::checkpoint(bool manual) {
    lastSave_ = session.run.ticks;
    if (!saveRun(file_, session.run)) {
        notify("Could not save. Check disk space and folder permissions.", Cue::Failure);
        return false;
    }
    filePresent_ = true;
    if (manual) notify("Saved your journey in Safira.", Cue::Success);
    return true;
}

bool Game::close() {
    const bool ok = !active_ || checkpoint();
    audio_.shutdown();
    return ok;
}

Screen Game::currentPlay() const {
    return session.run.story.talking ? Screen::Dialogue : Screen::Play;
}

void Game::setScreen(Screen next) {
    ui.screen = next;
    ui.selected = ui.scroll = 0;
    ui.mapSelection = -1;
    ui.options.clear();
    ui.text.clear();
    ui.toast.clear();
    confirmation_ = -1;
    pendingEnter_ = pendingTalk_ = false;
    bank_ = 0;
    const auto& run = session.run;
    switch (next) {
        case Screen::Title:
            ui.options = {"New story","How to play","Quit"};
            if (saved_) ui.options.insert(ui.options.begin(), "Continue");
            break;
        case Screen::Pause:
            ui.options = {"Resume","City map","Dispatch board","Journal","How to play",
                          "Return to depot","Save & return to title"};
            break;
        case Screen::Jobs: ui.jobs = jobMenu(run.jobs, session.city, run.player, run.cars); break;
        case Screen::Dialogue: ui.talk = storyTalk(run.story); break;
        case Screen::Journal: ui.journal = storyJournal(run.story); break;
        case Screen::Fleet:
            if (run.player.car >= 0) ui.selected = static_cast<int>(run.cars[run.player.car].model);
            break;
        default: break;
    }
}

void Game::open(Screen next) {
    parent_ = ui.screen;
    parentRow_ = ui.selected;
    if (next == Screen::Photo) photo.start(view);
    setScreen(next);
}

void Game::photoResult(bool success) {
    shutter = false;
    if (success) notify("Photograph saved to your Safira album.",Cue::Shutter);
    else notify("Could not write the photograph.",Cue::Failure);
}

void Game::resetWorld() {
    camera_.reset(session.run.player);
    trails.reset();
    motion_ = {};
    ui.path.clear();
    nextRoute_ = 0;
    lastSave_ = session.run.ticks;
    active_ = true;
    setScreen(currentPlay());
}

void Game::refreshRoute() {
    const auto from = session.run.player.pos;
    const auto& to = ui.target;
    if (!to.active) { ui.path.clear(); return; }
    const bool passed = ui.path.size()>2 && dot(ui.path[1]-from,ui.path[1]-ui.path.front())<=0;
    if (ui.path.empty() || distance(ui.path.back(),to.pos)>.1f || now_>=nextRoute_ ||
        passed || motion_.entered || motion_.exited) {
        const auto& player = session.run.player;
        ui.path = route(session.city, from, to.pos, player.car<0, player.vel);
        nextRoute_ = now_ + (session.run.player.car < 0 ? .35f : .16f);
    }
    if (ui.path.size() > 1) ui.path.front() = from;
}

void Game::prepareUi() {
    ui.realSeconds = now_;
    if (now_ >= expires_) ui.toast.clear();
    if (!active_) return;
    const auto& run = session.run;
    const auto& p = run.player;
    ui.heading = storyChapter(run.story);
    ui.story = storyTarget(run.story, session.city);
    ui.job = jobTarget(run.jobs, session.city);
    ui.customPin = run.pin.has_value();
    ui.target = session.destination();
    refreshRoute();
    ui.hint = motion_.hint;
    if (!run.jobs.active() && ui.story.active && distance(p.pos,ui.story.pos)<=storyRadius) {
        const auto sep = ui.story.detail.find(" / ");
        const auto action = sep == std::string::npos ? ui.story.title : ui.story.detail.substr(sep+3);
        ui.hint = lengthSq(p.vel)>16 ? "Slow down to meet your contact" : "[E] " + action;
    } else if (run.jobs.active() && distance(p.pos,ui.job.pos)<=7.5f && p.car>=0) {
        if (run.jobs.car>=0 && run.jobs.car!=p.car) ui.hint = "Return in your pickup car";
        else if (ui.job.detail.find("Drive through")==std::string::npos)
            ui.hint = lengthSq(p.vel)>9 ? "Slow down to stop" : "[E] " + ui.job.title;
    }
}

void Game::choose() {
    auto& r = session.run;
    int row = ui.selected;
    const auto confirmed = [this,row](std::string question) {
        if (confirmation_ == row) return true;
        confirmation_ = row;
        ui.toast.clear();
        ui.text = std::move(question);
        return false;
    };
    audio_.play(Cue::Click);
    switch (ui.screen) {
        case Screen::Title:
            if (saved_ && row == 0) {
                session.resume(*saved_);
                resetWorld();
                return;
            }
            switch (row - int(saved_.has_value())) {
                case 0:
                    if (filePresent_ && !confirmed("Replace the existing save? Select New story again to confirm.")) return;
                    session.start();
                    resetWorld();
                    checkpoint();
                    break;
                case 1: open(Screen::Help); break;
                case 2: running_ = false; break;
            }
            break;
        case Screen::Pause:
            if (r.story.talking && (row == 2 || row == 5)) {
                notify("Finish this conversation first.",Cue::Back);
                return;
            }
            switch (row) {
                case 0: setScreen(currentPlay()); break;
                case 1: open(Screen::Map); break;
                case 2: open(Screen::Jobs); break;
                case 3: open(Screen::Journal); break;
                case 4: open(Screen::Help); break;
                case 5:
                    if (!confirmed("Release any job and reset all car positions? Select again to confirm.")) return;
                    session.returnToDepot();
                    resetWorld();
                    if (checkpoint()) notify("Back at Safira Dispatch.");
                    break;
                case 6:
                    if (checkpoint()) {
                        saved_ = r;
                        session.start();
                        active_ = false;
                        trails.reset();
                        setScreen(Screen::Title);
                        notify("Journey saved.",Cue::Success);
                    }
                    break;
            }
            break;
        case Screen::Dialogue: {
            const int before = r.player.money;
            advanceStory(r.story,r.player,row);
            setScreen(currentPlay());
            if (checkpoint() && !r.story.talking) {
                if (r.story.ending) notify(storyChapter(r.story)+" / Explore the city at your leisure.",Cue::Success);
                else if (r.player.money > before)
                    notify("Journal updated   /   +D"+std::to_string(r.player.money-before),Cue::Cash);
                else notify("Journal updated. Press Tab to read your notes.",Cue::Message);
            }
            break;
        }
        case Screen::Jobs: {
            const bool valid = ui.jobs.at(row).enabled;
            const bool active = r.jobs.active();
            auto note = selectJob(r.jobs,session.city,r.player,r.cars,row);
            ui.jobs = jobMenu(r.jobs, session.city, r.player, r.cars);
            if (!valid) { notify(std::move(note), Cue::Back); return; }
            if ((!active && r.jobs.active()) || row == 8) {
                r.pin.reset();
                setScreen(Screen::Play);
            }
            if (checkpoint()) notify(std::move(note), row == 6 ? Cue::Repair : Cue::Success);
            break;
        }
        default: break;
    }
}

void Game::menu(const Input& in) {
    const auto screen = ui.screen;
    if (in.back || (screen == Screen::Map && in.map) || (screen == Screen::Jobs && in.board) ||
        (screen == Screen::Journal && in.journal) || (screen == Screen::Fleet && in.fleet && !in.horizontal) ||
        (screen == Screen::Guide && in.guide && !in.horizontal) || (screen == Screen::Photo && in.photo)) {
        audio_.play(Cue::Back);
        if (confirmation_ >= 0) { confirmation_ = -1; ui.text.clear(); return; }
        if (screen == Screen::Title) { ui.selected = int(ui.options.size())-1; return; }
        if (screen == Screen::Dialogue) { setScreen(Screen::Pause); return; }
        if (screen == Screen::Pause) { setScreen(currentPlay()); return; }
        setScreen(parent_);
        ui.selected = parentRow_;
        return;
    }
    if (screen == Screen::Pause) {
        if (in.photo) { open(Screen::Photo); return; }
        if (in.fleet) { open(Screen::Fleet); return; }
        if (in.guide) { open(Screen::Guide); return; }
    }
    if (screen == Screen::Photo) { shutter = in.accept; return; }
    if (screen == Screen::Map) {
        constexpr int count = int(Site::Count);
        if (in.moved || in.click) ui.mapSelection = -1;
        if (in.horizontal || in.vertical) {
            int& site = ui.mapSelection;
            if (site<0) site = in.vertical<0 ? count-1 : in.horizontal ? count/2 : 0;
            else site = (site + count + in.vertical + in.horizontal*(count/2))%count;
            audio_.play(Cue::Click);
        }
        if (in.clearPin) {
            session.run.pin.reset();
            notify("Pin removed.",Cue::Back);
        } else if (in.click || in.accept) {
            const auto pos = ui.mapSelection<0 ? mapPoint(session.city,ui.mouse) :
                std::optional<Vec>{session.city.places[ui.mapSelection].pos};
            if (pos) {
                session.setPin(*pos);
                notify("Pin set. Close the map to follow the route.",Cue::Click);
            }
        }
        return;
    }
    if (screen == Screen::Journal) {
        ui.scroll = std::clamp(ui.scroll + in.vertical - int(in.wheel*3),0,journalMaxScroll(ui));
        return;
    }
    const bool pages = screen == Screen::Guide || screen == Screen::Fleet;
    int count = int(ui.options.size());
    if (screen == Screen::Jobs) count = int(ui.jobs.size());
    if (screen == Screen::Dialogue) count = std::max(1,int(ui.talk.choices.size()));
    if (screen == Screen::Fleet) count = int(Model::Count);
    if (screen == Screen::Guide) count = guideCount();
    if (!count) return;
    const int hit = screen == Screen::Fleet ? fleetHit(in.mouse) : menuHit(ui);
    const int before = ui.selected;
    if (hit>=0 && (in.click || (in.moved && !pages))) ui.selected = hit;
    int delta = in.vertical;
    if (pages && !delta) delta = in.horizontal;
    if (!delta && in.wheel != 0) delta = in.wheel < 0 ? 1 : -1;
    ui.selected = (ui.selected + delta + count) % count;
    if (before != ui.selected) {
        if (pages || !in.click) audio_.play(Cue::Click);
        if (confirmation_>=0) { ui.text.clear(); confirmation_=-1; }
    }
    if (in.accept || (in.click && hit>=0)) choose();
}

void Game::tickWorld(const Input& in, float dt) {
    auto& r = session.run;
    if (in.back) { setScreen(Screen::Pause); return; }
    if (in.photo) { open(Screen::Photo); return; }
    if (in.map) { open(Screen::Map); return; }
    if (in.board) { open(Screen::Jobs); return; }
    if (in.journal) { open(Screen::Journal); return; }
    if (in.fleet) { open(Screen::Fleet); return; }
    if (in.guide) { open(Screen::Guide); return; }
    if (in.wheel) camera_.zoom(in.wheel);
    pendingEnter_ |= in.controls.enter;
    pendingTalk_ |= in.interact;
    bank_ += dt;
    float impact = 0;
    while (bank_ >= tick) {
        bank_ -= tick;
        auto controls = in.controls;
        controls.enter = std::exchange(pendingEnter_,false);
        const auto seen = r.jobs.discoveries;
        auto e = session.step(controls,std::exchange(pendingTalk_,false));
        motion_ = std::move(e.motion);
        impact = std::max(impact,motion_.impact);
        trails.advance(r.player,r.cars,motion_,conditions(r.seconds()).wet,tick);
        if (motion_.entered) audio_.play(Cue::DoorOpen);
        if (motion_.exited) audio_.play(Cue::DoorClose);
        if (r.story.talking) {
            setScreen(Screen::Dialogue);
            checkpoint();
            audio_.play(Cue::Message);
            break;
        }
        if (!e.message.empty())
            notify(std::move(e.message),seen!=r.jobs.discoveries ? Cue::Discover : e.earned ? Cue::Cash : Cue::Notify);
        if (e.checkpoint || r.ticks-lastSave_ >= 1800) checkpoint();
    }
    motion_.impact = impact;
}

void Game::frame(const Input& in, float dt) {
    dt = std::clamp(dt,0.f,.15f);
    now_ += dt;
    ui.mouse = in.mouse;
    if (in.mute) {
        muted_ = !muted_;
        audio_.setVolume(muted_ ? 0 : 1);
        notify(!audio_.ready() ? "Audio unavailable" : muted_ ? "Sound muted" : "Sound on");
    }
    if (ui.screen == Screen::Play) tickWorld(in,dt);
    else menu(in);
    if (active_ && in.save) checkpoint(true);

    const auto& r = session.run;
    const float time = active_ ? r.seconds() : std::fmod(now_,90.f);
    if (!active_) {
        bank_ += dt;
        while (bank_>=tick) {
            bank_ -= tick;
            live(session.city,session.life,r.player,r.cars,time,tick,false);
        }
    }
    prepareUi();
    view = ui.screen == Screen::Photo ? photo.frame(now_,dt) :
           camera_.frame(r.player,time,now_,dt,!active_);
    audio_.update(r.player,r.cars,session.life,in.controls,motion_,view.wet,time,dt,ui.screen!=Screen::Play);
}
} // namespace safira
