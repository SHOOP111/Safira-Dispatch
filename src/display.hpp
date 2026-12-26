#pragma once
#include "safira/grade.hpp"
#include <filesystem>

namespace safira {
class Game;
class Display {
public:
    bool init(bool requireShader);
    void render(Game&, bool scenery = false);
    void present() const;
    bool capture(const std::filesystem::path& file, bool verify) const;
    Rectangle viewport() const;
    void shutdown();
private:
    RenderTexture2D world_{}, canvas_{};
    Grade grade_;
};
int showcase(Display&,const std::filesystem::path& output);
} // namespace safira
