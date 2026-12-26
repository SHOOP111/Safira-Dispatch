#include "game.hpp"
#include "display.hpp"
#include "safira/icon.hpp"
#include <iostream>
#include <string_view>

int main(int argc,char** argv) {
    using namespace safira;
    std::filesystem::path output;
    bool sound = true;
    for (int i=1;i<argc;++i) {
        const std::string_view flag = argv[i];
        if (flag=="--silent") sound = false;
        else if (flag=="--smoke" && i+1<argc) output = argv[++i];
        else {
            std::cout << "Usage: SafiraDispatch [--silent] [--smoke output-directory]\n";
            return flag=="--help" ? 0 : 2;
        }
    }

    const bool smoke = !output.empty();
    SetConfigFlags(FLAG_WINDOW_RESIZABLE | (smoke ? 0 : FLAG_VSYNC_HINT));
    InitWindow(1280,720,"Safira Dispatch  |  A Cup for the Road");
    if (!IsWindowReady()) return 1;
    SetWindowMinSize(800,450);
    SetExitKey(KEY_NULL);
    setGameIcon();
    Display display;
    int status = 0;
    if (!display.init(smoke)) {
        TraceLog(LOG_ERROR,"Unable to initialize renderer");
        status = 1;
    } else if (smoke) {
        status = showcase(display,output);
    } else {
        SetTargetFPS(120);
        Game game(campaignPath(),sound);
        while (game.running() && !WindowShouldClose()) {
            if (IsKeyPressed(KEY_F11)) ToggleBorderlessWindowed();
            auto input = readInput(display.viewport(),game.session.run.player.car>=0);
            if (!IsWindowFocused() && game.ui.screen==Screen::Play) input.back = true;
            game.frame(input,GetFrameTime());
            display.render(game);
            display.present();
        }
        if (!game.close()) {
            TraceLog(LOG_WARNING,"Unable to save on window close");
            status = 1;
        }
    }
    display.shutdown();
    CloseWindow();
    return status;
}
