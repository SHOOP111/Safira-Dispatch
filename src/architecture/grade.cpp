#include "safira/grade.hpp"
#include "safira/session.hpp"

#include <rlgl.h>

namespace safira {
namespace {

// All source palettes are painted in display space. A single bilinear
// lookup keeps the thin roof ribs, lane markings and lanterns sharp.
constexpr char fragment[] = R"glsl(#version 330
in vec2 fragTexCoord;
in vec4 fragColor;
out vec4 finalColor;

uniform sampler2D texture0;
uniform vec4 colDiffuse;
uniform vec3 uLight; // night, wet pavement, low sun

void main() {
    vec3 c = texture(texture0, fragTexCoord).rgb;
    float luma = dot(c, vec3(0.213, 0.715, 0.072));

    // Keep warm masonry and blue-green joinery distinct in the sun.
    vec3 day = c + 0.036 * (c - vec3(luma));
    vec3 gold = (vec3(1.0) - c) * c * vec3(0.225, 0.057, -0.160);
    gold += vec3(0.012, 0.002, 0.024) * (1.0 - luma);
    day += gold * uLight.z;

    // Lift the ink shadows into a cool blue while letting roads stay
    // lighter than glass and dark paint. Wet surfaces already have
    // reflections and deeper asphalt in the world pass.
    vec3 moon = c * vec3(0.44, 0.54, 0.635) + vec3(0.014, 0.044, 0.081);
    moon += luma * vec3(-0.041, 0.034, 0.007);
    vec3 color = mix(day, moon, uLight.x);
    vec3 rain = mix(color, vec3(luma), 0.064);
    rain = rain * vec3(0.918, 0.958, 0.990) + vec3(0.002, 0.008, 0.014);
    color = mix(color, rain, uLight.y);

    // Amber windows have a stronger green-blue separation than limestone.
    // A separate narrow mask catches brake lights and traffic signals.
    float redPeak = smoothstep(0.927, 0.999, c.r);
    float amber = smoothstep(0.53, 0.70, c.g) * smoothstep(0.170, 0.275, c.g - c.b);
    float brake = smoothstep(0.58, 0.79, c.r - c.g);
    float signal = smoothstep(0.82, 0.97, c.g) * smoothstep(0.36, 0.62, c.g - c.r);
    float white = 0.67 * smoothstep(0.86, 0.995, min(c.b, min(c.r, c.g)));
    float lamp = max(max(white, signal), redPeak * max(amber, brake));
    color = mix(color, c, lamp * uLight.x);

    // DrawTexturePro handles the Y flip. A symmetric falloff works for
    // either texture orientation and for both supersampling resolutions.
    vec2 uv = 2.0 * fragTexCoord - 1.0;
    float edge = 0.5 * dot(uv, uv);
    color *= 1.0 - (0.094 + 0.041 * uLight.x) * edge * edge;

    // The world fills its target. Its shadows have already been blended.
    finalColor = vec4(clamp(color, 0.0, 1.0), 1.0) * colDiffuse * fragColor;
}
)glsl";

} // namespace

bool Grade::load() {
    if (lightLocation_ >= 0) return true;
    shader_ = LoadShaderFromMemory(nullptr, fragment);
    // A link failure can return raylib's default shader. Leave it untouched
    // and allow the normal texture blit to proceed on unsupported systems.
    if (!shader_.id || shader_.id == rlGetShaderIdDefault()) {
        shader_ = {};
        return false;
    }
    lightLocation_ = GetShaderLocation(shader_, "uLight");
    if (lightLocation_ < 0) {
        unload();
        return false;
    }
    return true;
}

void Grade::begin(const View& view) {
    if (lightLocation_ < 0 || active_) return;
    const float wet = std::clamp(view.wet, 0.f, 1.f);
    const float sun = conditions(view.seconds).dusk * (1.f - .67f*wet);
    const float values[] = {std::clamp(view.night, 0.f, 1.f), wet, sun};
    BeginShaderMode(shader_);
    SetShaderValue(shader_, lightLocation_, values, SHADER_UNIFORM_VEC3);
    active_ = true;
}

void Grade::end() {
    if (!active_) return;
    EndShaderMode();
    active_ = false;
}

void Grade::unload() {
    end();
    if (shader_.id) UnloadShader(shader_);
    shader_ = {};
    lightLocation_ = -1;
}

} // namespace safira
