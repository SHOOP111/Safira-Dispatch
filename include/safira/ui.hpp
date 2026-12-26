#pragma once

#include "safira/jobs.hpp"
#include "safira/view.hpp"
#include <optional>

namespace safira {

enum class Screen { Title, Play, Pause, Map, Journal, Jobs, Dialogue, Help, Fleet, Guide, Photo };

// Presentation data in the same 1280 x 720 coordinate space as the game canvas.
struct UiState {
    Screen screen{Screen::Title};
    int selected{};                // zero-based menu index
    int scroll{};                  // journal lines from top
    int mapSelection{-1};          // Site index, or -1 to use mouse hover
    float realSeconds{};           // keeps UI animation independent of the game clock
    Vec mouse{};
    std::string heading, text, hint, toast;
    std::vector<std::string> options, journal; // title/pause choices and journal entries
    std::vector<JobRow> jobs;
    Talk talk;
    Target target, story, job;
    bool customPin{};
    std::vector<Vec> path;
};

// Call once after window creation, and once before closing the window.
void loadUi();
void unloadUi();
Font uiFont(); // borrowed until unloadUi()
void drawUi(const City&, const Player&, const std::vector<Car>&, const View&, const UiState&);

Rect mapRect();
std::optional<Vec> mapPoint(Vec mouse);
std::optional<Vec> mapPoint(const City&, Vec mouse); // also resolves place directory rows
int menuHit(const UiState&);        // -1 outside a menu item
int journalMaxScroll(const UiState&);

} // namespace safira
