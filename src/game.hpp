#pragma once

#include "safira/audio.hpp"
#include "safira/camera.hpp"
#include "safira/photo.hpp"
#include "safira/save.hpp"
#include "safira/session.hpp"
#include "safira/trails.hpp"
#include "safira/ui.hpp"
#include <filesystem>

namespace safira {

// Input is sampled once per presentation frame. Game buffers physical
// actions until a fixed step and consumes menu actions immediately.
struct Input {
    Controls controls;
    Vec mouse{-1,-1};
    float wheel{};
    int vertical{}, horizontal{};
    bool click{}, moved{}, clearPin{}, back{}, accept{}, interact{};
    bool map{}, board{}, journal{}, fleet{}, guide{}, save{}, mute{}, photo{};
};
Input readInput(Rectangle viewport, bool driving);
std::filesystem::path campaignPath();

class Game {
public:
    explicit Game(std::filesystem::path file, bool sound);
    void frame(const Input&, float dt);
    bool close();
    void photoResult(bool success);
    std::filesystem::path album() const { return file_.parent_path()/"album"; }
    bool running() const { return running_; }
    Session session;
    UiState ui;
    View view;
    Trails trails;
    Photo photo;
    bool shutter{};
private:
    void setScreen(Screen next);
    void open(Screen next);
    void resetWorld();
    void prepareUi();
    void refreshRoute();
    void choose();
    void menu(const Input&);
    void tickWorld(const Input&, float dt);
    void notify(std::string message, Cue cue = Cue::Notify);
    bool checkpoint(bool manual = false);
    Screen currentPlay() const;

    CameraRig camera_;
    Audio audio_;
    std::filesystem::path file_;
    std::optional<Run> saved_;
    Screen parent_{Screen::Play};
    Motion motion_;
    float now_{}, bank_{}, expires_{}, nextRoute_{};
    std::uint64_t lastSave_{};
    bool active_{}, running_{true}, muted_{}, pendingEnter_{}, pendingTalk_{}, filePresent_{};
    int confirmation_{-1}, parentRow_{};
};
} // namespace safira
