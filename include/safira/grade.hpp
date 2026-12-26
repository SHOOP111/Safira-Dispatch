#pragma once

#include "safira/view.hpp"

namespace safira {

// Bracket the world texture blit. UI is drawn after end().
class Grade {
public:
    Grade() = default;
    Grade(const Grade&) = delete;
    Grade& operator=(const Grade&) = delete;

    bool load();
    void begin(const View& view);
    void end();
    void unload();

private:
    Shader shader_{};
    int lightLocation_{-1};
    bool active_{};
};

} // namespace safira
