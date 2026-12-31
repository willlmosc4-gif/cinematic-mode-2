#pragma once
// Color grading (repaints each finished frame) and the Bars / Color menu folders.

#include <atomic>
#include <cstdlib>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <dlfcn.h>
#include <EGL/egl.h>
#include <GLES3/gl3.h>

#include <pl/ModMenu.hpp>
#include <pl/ModMenuConfig.hpp>
#include <pl/memory/Hook.hpp>

namespace fx {

inline std::atomic<bool> on{false};
inline std::atomic<int> saturation{100}, contrast{100}, exposure{0};
inline std::atomic<int> highlights{0}, grain{0}, vignette{0}, preset{0};

#define SAT_FN(n) decltype(&::n) n = nullptr;
#define SAT_GL(X) \
    X(glGetIntegerv) X(glGetBooleanv) X(glIsEnabled) X(glEnable) X(glDisable) \
    X(glActiveTexture) X(glBindTexture) X(glGenTextures) X(glTexImage2D) \
    X(glTexParameteri) X(glCopyTexSubImage2D) X(glBindFramebuffer) \
    X(glBindSampler) X(glViewport) X(glColorMask) X(glUseProgram) \
    X(glGenVertexArrays) X(glBindVertexArray) X(glDrawArrays) \
    X(glCreateShader) X(glShaderSource) X(glCompileShader) X(glCreateProgram) \
    X(glAttachShader) X(glLinkProgram) X(glGetProgramiv) X(glDeleteShader) \
    X(glGetUniformLocation) X(glUniform1f) X(glUniform3f)

struct Api {
    SAT_GL(SAT_FN)
    SAT_FN(eglSwapBuffers)
    SAT_FN(eglQuerySurface)
    SAT_FN(eglGetCurrentContext)
};
inline Api api;
inline decltype(&::eglSwapBuffers) original = nullptr;
inline pl::memory::HookHandle hookHandle;

inline GLuint compile(GLenum type, const char *src) {
    GLuint s = api.glCreateShader(type);
    api.glShaderSource(s, 1, &src, nullptr);
    api.glCompileShader(s);
    return s;
}

inline void apply(int width, int height) {
    static EGLContext context = EGL_NO_CONTEXT;
    static GLuint program = 0, texture = 0, vao = 0;
    static GLint satLoc, conLoc, expLoc, highLoc, grainLoc, vigLoc, tintLoc, liftLoc, timeLoc;
    static unsigned frameCount = 0;
    static int texW = 0, texH = 0;

    // Remember the game's graphics state
    GLint oldProgram, oldActive, oldTexture, oldSampler, oldVao, oldRead, oldDraw, view[4];
    GLboolean mask[4];
    api.glGetIntegerv(GL_CURRENT_PROGRAM, &oldProgram);
    api.glGetIntegerv(GL_ACTIVE_TEXTURE, &oldActive);
    api.glActiveTexture(GL_TEXTURE0);
    api.glGetIntegerv(GL_TEXTURE_BINDING_2D, &oldTexture);
    api.glGetIntegerv(GL_SAMPLER_BINDING, &oldSampler);
    api.glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &oldVao);
    api.glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &oldRead);
    api.glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &oldDraw);
    api.glGetIntegerv(GL_VIEWPORT, view);
    api.glGetBooleanv(GL_COLOR_WRITEMASK, mask);

    const GLenum caps[] = {GL_BLEND, GL_DEPTH_TEST, GL_CULL_FACE, GL_SCISSOR_TEST,
                           GL_STENCIL_TEST, GL_RASTERIZER_DISCARD};
    GLboolean was[6];
    for (int i = 0; i < 6; ++i) {
        was[i] = api.glIsEnabled(caps[i]);
        api.glDisable(caps[i]);
    }

    if (context != api.eglGetCurrentContext()) {
        context = api.eglGetCurrentContext();
        const char *vs =
            "#version 300 es\n"
            "out vec2 uv;\n"
            "void main(){ uv = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2);\n"
            "gl_Position = vec4(uv * 2.0 - 1.0, 0.0, 1.0); }\n";
        const char *fs =
            "#version 300 es\n"
            "precision highp float;\n"
            "in vec2 uv; out vec4 color;\n"
            "uniform sampler2D frame;\n"
            "uniform float sat, con, expo, high, grain, vig, lift, time;\n"
            "uniform vec3 tint;\n"
            "const vec3 W = vec3(0.2126, 0.7152, 0.0722);\n"
            "void main(){ vec3 c = texture(frame, uv).rgb;\n"
            "c *= pow(2.0, expo);\n"
            "c += high * 0.35 * smoothstep(0.5, 1.0, dot(c, W));\n"
            "c = (c - 0.5) * con + 0.5;\n"
            "c = mix(vec3(dot(c, W)), c, sat);\n"
            "c = c * tint + lift * (1.0 - c);\n"
            "c *= 1.0 - vig * smoothstep(0.3, 0.75, distance(uv, vec2(0.5)));\n"
            "float n = fract(sin(dot(gl_FragCoord.xy + time, vec2(12.9898, 78.233))) * 43758.5453);\n"
            "c += (n - 0.5) * grain * 0.25;\n"
            "color = vec4(clamp(c, 0.0, 1.0), 1.0); }\n";
        const GLuint v = compile(GL_VERTEX_SHADER, vs);
        const GLuint f = compile(GL_FRAGMENT_SHADER, fs);
        program = api.glCreateProgram();
        api.glAttachShader(program, v);
        api.glAttachShader(program, f);
        api.glLinkProgram(program);
        api.glDeleteShader(v);
        api.glDeleteShader(f);
        GLint linked = 0;
        api.glGetProgramiv(program, GL_LINK_STATUS, &linked);
        if (!linked) program = 0;
        if (program) {
            auto loc = [&](const char *n) { return api.glGetUniformLocation(program, n); };
            satLoc = loc("sat"); conLoc = loc("con"); expLoc = loc("expo");
            highLoc = loc("high"); grainLoc = loc("grain"); vigLoc = loc("vig");
            tintLoc = loc("tint"); liftLoc = loc("lift"); timeLoc = loc("time");
        }
        api.glGenTextures(1, &texture);
        api.glGenVertexArrays(1, &vao);
        texW = texH = 0;
    }

    if (program) {
        api.glBindFramebuffer(GL_FRAMEBUFFER, 0);
        api.glBindTexture(GL_TEXTURE_2D, texture);
        api.glBindSampler(0, 0);
        if (width != texW || height != texH) {
            texW = width;
            texH = height;
            api.glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, width, height, 0, GL_RGB,
                             GL_UNSIGNED_BYTE, nullptr);
            api.glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
            api.glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        }
        api.glCopyTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 0, 0, width, height);
        api.glViewport(0, 0, width, height);
        api.glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_FALSE);
        api.glUseProgram(program);
        // Preset: saturation, contrast, lift, red, green, blue (stacks on the sliders)
        static const float P[5][6] = {
            {1.00f, 1.00f, 0.00f, 1.00f, 1.00f, 1.00f},   // None
            {1.35f, 1.12f, 0.00f, 1.00f, 1.00f, 1.00f},   // Vivid
            {0.85f, 0.90f, 0.06f, 1.04f, 1.00f, 0.95f},   // Soft Film
            {0.00f, 1.15f, 0.00f, 1.00f, 1.00f, 1.00f},   // B&W
            {1.05f, 1.03f, 0.00f, 1.10f, 1.00f, 0.88f}};  // Warm
        const float *p = P[preset.load()];
        api.glUniform1f(satLoc, saturation.load() / 100.0f * p[0]);
        api.glUniform1f(conLoc, contrast.load() / 100.0f * p[1]);
        api.glUniform1f(liftLoc, p[2]);
        api.glUniform3f(tintLoc, p[3], p[4], p[5]);
        api.glUniform1f(expLoc, exposure.load() / 100.0f);
        api.glUniform1f(highLoc, highlights.load() / 100.0f);
        api.glUniform1f(grainLoc, grain.load() / 100.0f);
        api.glUniform1f(vigLoc, vignette.load() / 100.0f);
        api.glUniform1f(timeLoc, static_cast<float>(++frameCount % 97));
        api.glBindVertexArray(vao);
        api.glDrawArrays(GL_TRIANGLES, 0, 3);
    }

    // Put everything back
    api.glBindVertexArray(oldVao);
    api.glUseProgram(oldProgram);
    api.glBindTexture(GL_TEXTURE_2D, oldTexture);
    api.glBindSampler(0, oldSampler);
    api.glActiveTexture(oldActive);
    api.glBindFramebuffer(GL_READ_FRAMEBUFFER, oldRead);
    api.glBindFramebuffer(GL_DRAW_FRAMEBUFFER, oldDraw);
    api.glViewport(view[0], view[1], view[2], view[3]);
    api.glColorMask(mask[0], mask[1], mask[2], mask[3]);
    for (int i = 0; i < 6; ++i)
        if (was[i]) api.glEnable(caps[i]);
}

inline EGLBoolean swapDetour(EGLDisplay display, EGLSurface surface) {
    if (on && api.eglGetCurrentContext() != EGL_NO_CONTEXT) {
        EGLint w = 0, h = 0;
        api.eglQuerySurface(display, surface, EGL_WIDTH, &w);
        api.eglQuerySurface(display, surface, EGL_HEIGHT, &h);
        if (w > 0 && h > 0) apply(w, h);
    }
    return original(display, surface);
}

inline bool loadApi() {
    void *egl = dlopen("libEGL.so", RTLD_NOW);
    void *gl = dlopen("libGLESv3.so", RTLD_NOW);
    if (!egl || !gl) return false;
    bool ok = true;
#define SAT_LOAD(lib, n) \
    api.n = reinterpret_cast<decltype(&::n)>(dlsym(lib, #n)); ok = ok && api.n;
#define SAT_LOAD_GL(n) SAT_LOAD(gl, n)
    SAT_GL(SAT_LOAD_GL)
    SAT_LOAD(egl, eglSwapBuffers)
    SAT_LOAD(egl, eglQuerySurface)
    SAT_LOAD(egl, eglGetCurrentContext)
    return ok;
}

inline void set(std::string_view key, const std::string &value) {
    const int n = std::atoi(value.c_str());
    if (key == "gradeOn") on = value == "true" || value == "1";
    if (key == "saturation") saturation = n;
    if (key == "contrast") contrast = n;
    if (key == "exposure") exposure = n;
    if (key == "highlights") highlights = n;
    if (key == "grain") grain = n;
    if (key == "vignette") vignette = n;
    if (key == "preset") preset = (n >= 0 && n < 5) ? n : 0;
    if (key == "reset") {
        saturation = 100;
        contrast = 100;
        exposure = highlights = grain = vignette = preset = 0;
        on = false;
    }
}

// Lays the module's settings out in two folders
inline void addFolders(const char *moduleId) {
    using Type = pl::modmenu::ConfigControlTypeV2;
    pl::modmenu::ConfigSchemaBuilder schema;
    schema.category("bars", "Bars").category("color", "Color").defaultCategory("bars");

    auto add = [&](const char *folder, const char *key, const char *title, Type type,
                   const char *def, const char *min = "", const char *max = "") {
        pl::modmenu::ConfigNodeV2 node;
        node.id = node.key = key;
        node.category = folder;
        node.title = title;
        node.type = type;
        node.defaultValue = def;
        node.minValue = min;
        node.maxValue = max;
        schema.node(node);
    };
    auto choice = [&](const char *folder, const char *key, const char *title, const char *def,
                      std::vector<pl::modmenu::ConfigOptionV2> options) {
        pl::modmenu::ConfigNodeV2 node;
        node.id = node.key = key;
        node.category = folder;
        node.title = title;
        node.type = Type::Choice;
        node.choiceStyle = pl::modmenu::ConfigChoiceStyleV2::Segmented;
        node.defaultValue = def;
        node.options = std::move(options);
        schema.node(node);
    };
    auto font = [&](const char *key, const char *title) {
        pl::modmenu::ConfigOptionV2 blocky, sans;
        blocky.value = "true";
        blocky.label = "Blocky";
        sans.value = "false";
        sans.label = "Sans";
        choice("bars", key, title, "true", {blocky, sans});
    };

    add("bars", "barSize", "Bar Size", Type::SliderInt, "120", "0", "400");
    add("bars", "opacity", "Bar Opacity %", Type::SliderInt, "100", "0", "100");
    add("bars", "color", "Bar Colour", Type::Color, "#000000");
    font("barsBlocky", "Bars Font");
    font("uiBlocky", "UI Font");
    add("bars", "buttonOpacity", "Button Opacity %", Type::SliderInt, "100", "10", "100");
    add("bars", "reset", "Reset Settings", Type::Button, "");

    add("color", "gradeOn", "Color Grading", Type::Toggle, "false");
    const char *names[] = {"None", "Vivid", "Soft Film", "B&W", "Warm"};
    const char *values[] = {"0", "1", "2", "3", "4"};
    std::vector<pl::modmenu::ConfigOptionV2> presets;
    for (int i = 0; i < 5; ++i) {
        pl::modmenu::ConfigOptionV2 option;
        option.value = values[i];
        option.label = names[i];
        presets.push_back(option);
    }
    choice("color", "preset", "Preset", "0", presets);
    add("color", "saturation", "Saturation %", Type::SliderInt, "100", "0", "200");
    add("color", "contrast", "Contrast %", Type::SliderInt, "100", "50", "150");
    add("color", "exposure", "Exposure", Type::SliderInt, "0", "-100", "100");
    add("color", "highlights", "Highlights", Type::SliderInt, "0", "-100", "100");
    add("color", "grain", "Grain", Type::SliderInt, "0", "0", "100");
    add("color", "vignette", "Vignette", Type::SliderInt, "0", "0", "100");

    pl::modmenu::setConfigSchemaJson(moduleId, schema.toJson());
}

inline void start(const char *moduleId) {
    addFolders(moduleId);
    if (!loadApi()) return;
    hookHandle = pl::memory::HookHandle(
        reinterpret_cast<void *>(api.eglSwapBuffers),
        reinterpret_cast<void *>(&swapDetour),
        reinterpret_cast<void **>(&original), pl::memory::HookPriority::Normal);
}

}  // namespace fx
