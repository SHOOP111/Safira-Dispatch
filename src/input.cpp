#include "game.hpp"

#include <cstdlib>
#include <cmath>

namespace safira {

std::filesystem::path campaignPath() {
#ifdef _WIN32
    if (const auto* dir = _wgetenv(L"LOCALAPPDATA"); dir && *dir)
        return std::filesystem::path(dir) / "SafiraDispatch" / "campaign.sav";
#else
    if (const auto* dir = std::getenv("XDG_DATA_HOME"); dir && *dir)
        return std::filesystem::path(dir) / "safira-dispatch" / "campaign.sav";
    if (const auto* dir = std::getenv("HOME"); dir && *dir)
        return std::filesystem::path(dir) / ".local/share/safira-dispatch/campaign.sav";
#endif
    return "campaign.sav";
}

Input readInput(Rectangle viewport, bool driving) {
    Input in;
    const bool pad = IsGamepadAvailable(0);
    auto pressed = [pad](int button) { return pad && IsGamepadButtonPressed(0, button); };
    auto held = [pad](int button) { return pad && IsGamepadButtonDown(0, button); };
    auto axis = [pad](int id) {
        if (!pad) return 0.f;
        const float x = GetGamepadAxisMovement(0,id);
        return std::copysign(std::max(0.f, std::abs(x)-.18f)/.82f, x);
    };
    auto& c = in.controls;
    c.move = {float(IsKeyDown(KEY_D) || IsKeyDown(KEY_RIGHT)) - (IsKeyDown(KEY_A) || IsKeyDown(KEY_LEFT)),
              float(IsKeyDown(KEY_S) || IsKeyDown(KEY_DOWN)) - (IsKeyDown(KEY_W) || IsKeyDown(KEY_UP))};
    if (c.move.x == 0) c.move.x = axis(GAMEPAD_AXIS_LEFT_X);
    if (c.move.y == 0) {
        c.move.y = axis(GAMEPAD_AXIS_LEFT_Y);
        if (pad && driving) {
            const float pedals = .5f * (GetGamepadAxisMovement(0,GAMEPAD_AXIS_LEFT_TRIGGER)
                                     - GetGamepadAxisMovement(0,GAMEPAD_AXIS_RIGHT_TRIGGER));
            if (std::abs(pedals)>.05f) c.move.y = pedals;
        }
    }
    c.sprint = IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT) || held(GAMEPAD_BUTTON_RIGHT_FACE_LEFT);
    c.brake = IsKeyDown(KEY_SPACE) || held(GAMEPAD_BUTTON_RIGHT_FACE_LEFT);
    c.horn = IsKeyDown(KEY_H) || held(GAMEPAD_BUTTON_LEFT_THUMB);
    c.enter = IsKeyPressed(KEY_F) || pressed(GAMEPAD_BUTTON_RIGHT_FACE_UP);
    in.interact = IsKeyPressed(KEY_E) || pressed(GAMEPAD_BUTTON_RIGHT_FACE_DOWN);
    in.accept = IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER) || pressed(GAMEPAD_BUTTON_RIGHT_FACE_DOWN);
    in.back = IsKeyPressed(KEY_ESCAPE) || pressed(GAMEPAD_BUTTON_RIGHT_FACE_RIGHT) || pressed(GAMEPAD_BUTTON_MIDDLE_RIGHT);
    in.map = IsKeyPressed(KEY_M) || pressed(GAMEPAD_BUTTON_MIDDLE_LEFT);
    in.board = IsKeyPressed(KEY_J) || pressed(GAMEPAD_BUTTON_RIGHT_TRIGGER_1);
    in.journal = IsKeyPressed(KEY_TAB) || pressed(GAMEPAD_BUTTON_LEFT_TRIGGER_1);
    in.guide = IsKeyPressed(KEY_I) || pressed(GAMEPAD_BUTTON_LEFT_FACE_RIGHT);
    in.fleet = IsKeyPressed(KEY_G) || pressed(GAMEPAD_BUTTON_LEFT_FACE_LEFT);
    in.save = IsKeyPressed(KEY_F5);
    in.mute = IsKeyPressed(KEY_V);
    in.photo = IsKeyPressed(KEY_P);
    in.vertical = int(IsKeyPressed(KEY_DOWN) || IsKeyPressedRepeat(KEY_DOWN) || IsKeyPressed(KEY_S) || pressed(GAMEPAD_BUTTON_LEFT_FACE_DOWN))
                - int(IsKeyPressed(KEY_UP) || IsKeyPressedRepeat(KEY_UP) || IsKeyPressed(KEY_W) || pressed(GAMEPAD_BUTTON_LEFT_FACE_UP));
    in.horizontal = int(IsKeyPressed(KEY_RIGHT) || IsKeyPressed(KEY_D) || pressed(GAMEPAD_BUTTON_LEFT_FACE_RIGHT))
                  - int(IsKeyPressed(KEY_LEFT) || IsKeyPressed(KEY_A) || pressed(GAMEPAD_BUTTON_LEFT_FACE_LEFT));
    const auto p = GetMousePosition();
    const auto delta = GetMouseDelta();
    in.mouse = {(p.x-viewport.x)*1280/std::max(1.f,viewport.width),(p.y-viewport.y)*720/std::max(1.f,viewport.height)};
    in.click = IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
    in.clearPin = IsMouseButtonPressed(MOUSE_BUTTON_RIGHT) || IsKeyPressed(KEY_DELETE) || pressed(GAMEPAD_BUTTON_RIGHT_FACE_LEFT);
    in.moved = delta.x != 0 || delta.y != 0;
    in.wheel = GetMouseWheelMove();
    return in;
}
} // namespace safira
