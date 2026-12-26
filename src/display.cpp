#include "display.hpp"
#include "game.hpp"
#include "safira/actors.hpp"
#include "safira/architecture.hpp"
#include "safira/atmosphere.hpp"
#include "safira/guidance.hpp"
#include "safira/photo_ui.hpp"
#include "safira/streets.hpp"
#include <rlgl.h>

#include <chrono>
#include <fstream>

namespace safira {
namespace {
constexpr int width = 1280, height = 720;
constexpr Rectangle scene{0,0,width,height};
constexpr Color nightSky{8,27,43,255};
void blit(const RenderTexture2D& source, Rectangle dest) {
    Rectangle uv{0,0,float(source.texture.width),-float(source.texture.height)};
    DrawTexturePro(source.texture,uv,dest,{},0,WHITE);
}
} // namespace

bool Display::init(bool requireShader) {
    // A 2x world target provides four depth-tested samples per canvas pixel.
    // Keep type and vector UI in their native pixel grid.
    world_ = LoadRenderTexture(width*2,height*2);
    if (!IsRenderTextureValid(world_)) world_ = LoadRenderTexture(width,height);
    canvas_ = LoadRenderTexture(width,height);
    if (!IsRenderTextureValid(canvas_) || !IsRenderTextureValid(world_)) return false;
    SetTextureFilter(world_.texture,TEXTURE_FILTER_BILINEAR);
    SetTextureFilter(canvas_.texture,TEXTURE_FILTER_BILINEAR);
    rlSetClipPlanes(.5,1200);
    loadUi();
    const bool loaded = grade_.load();
    return loaded || !requireShader;
}

Rectangle Display::viewport() const {
    const float sx = float(GetScreenWidth()), sy = float(GetScreenHeight());
    const float scale = std::min(sx/width,sy/height);
    return {(sx-width*scale)*.5f,(sy-height*scale)*.5f,width*scale,height*scale};
}

void Display::render(Game& game, bool scenery) {
    const auto& s = game.session;
    const auto& view = game.view;
    const auto& ui = game.ui;
    const bool photo = ui.screen == Screen::Photo;
    const bool routeVisible = !scenery && ui.screen==Screen::Play;

    BeginTextureMode(world_);
    ClearBackground(view.night>.55f ? nightSky : Color{160,206,211,255});
    BeginMode3D(view.camera);
    rlDisableBackfaceCulling();
    drawStreets(s.city,view);
    drawArchitecture(s.city,view);
    drawActors(view,s.run.player,s.run.cars,s.life);
    game.trails.draw(view);
    if (routeVisible) drawRoute(view,ui.path,ui.target);
    rlDrawRenderBatchActive();
    rlEnableBackfaceCulling();
    EndMode3D();
    EndTextureMode();

    BeginTextureMode(canvas_);
    ClearBackground(nightSky);
    grade_.begin(view);
    blit(world_,scene);
    grade_.end();
    // Keep the composite opaque even where several translucent layers meet.
    rlSetBlendFactorsSeparate(RL_SRC_ALPHA,RL_ONE_MINUS_SRC_ALPHA,RL_ONE,
                              RL_ONE_MINUS_SRC_ALPHA,RL_FUNC_ADD,RL_FUNC_ADD);
    BeginBlendMode(BLEND_CUSTOM_SEPARATE);
    drawAtmosphere(view,s.run.player);
    if (photo && game.shutter) {
        EndTextureMode();
        const auto stamp = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::system_clock::now().time_since_epoch()).count();
        const auto file = game.album()/("Safira-"+std::to_string(stamp)+".png");
        game.photoResult(capture(file,false));
        BeginTextureMode(canvas_);
    }
    if (photo && !scenery) {
        if (game.photo.overlay()) drawPhotoUI(view,ui.toast);
    } else if (!scenery) {
        if (routeVisible) drawBeacon(view,ui.target);
        drawUi(s.city,s.run.player,s.run.cars,view,ui);
    }
    EndBlendMode();
    EndTextureMode();
}

void Display::present() const {
    BeginDrawing();
    ClearBackground({4,17,23,255});
    blit(canvas_,viewport());
    EndDrawing();
}

bool Display::capture(const std::filesystem::path& file, bool verify) const {
    std::error_code error;
    if (file.has_parent_path()) std::filesystem::create_directories(file.parent_path(),error);
    if (error) return false;
    Image image = LoadImageFromTexture(canvas_.texture);
    if (!image.data) return false;
    ImageFlipVertical(&image);
    bool ok = image.width==width && image.height==height;
    if (verify && ok) {
        // A black framebuffer can still produce a perfectly valid PNG.
        int lo = 765, hi = 0;
        for (int y=8;y<height;y+=12) for (int x=8;x<width;x+=12) {
            const Color c = GetImageColor(image,x,y);
            const int brightness = c.r+c.g+c.b;
            lo = std::min(lo,brightness);
            hi = std::max(hi,brightness);
        }
        ok = hi-lo > 120;
    }
    int size = 0;
    auto* data = ExportImageToMemory(image,".png",&size);
    if (data && size>0) {
        std::ofstream out(file,std::ios::binary);
        out.write(reinterpret_cast<const char*>(data),size);
        out.close();
        ok = ok && out.good();
    } else ok = false;
    if (data) MemFree(data);
    UnloadImage(image);
    return ok;
}

void Display::shutdown() {
    grade_.unload();
    unloadUi();
    if (canvas_.id) UnloadRenderTexture(canvas_);
    if (world_.id) UnloadRenderTexture(world_);
}

} // namespace safira
