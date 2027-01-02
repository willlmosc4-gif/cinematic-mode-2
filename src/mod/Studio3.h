#pragma once
// Color grading, grain, film presets, menu folders and saved settings.

#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <map>
#include <mutex>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

#include <dlfcn.h>
#include <EGL/egl.h>
#include <GLES3/gl3.h>

#include <pl/ModMenu.hpp>
#include <pl/ModMenuConfig.hpp>
#include <pl/memory/Hook.hpp>

namespace fx {

enum { SAT, VIBR, CON, EXPO, GAMMA, HIGH, SHAD, WHITE, BLACK, TEMP, TINT, HUE, RED, GREEN, BLUE, FADE, SPLIT, SHARP, HALA, CHROMA, VIG, ROLL, RSPEED, GRAIN, COUNT };
inline const char *Keys[COUNT] = {"saturation", "vibrance", "contrast", "exposure", "gamma", "highlights", "shadows", "whites", "blacks", "temperature", "tint", "hue", "red", "green", "blue", "fade", "split", "sharpness", "halation", "aberration", "vignette", "rolling", "rollSpeed", "grain"};
inline const char *Titles[COUNT] = {"Saturation %", "Vibrance", "Contrast %", "Exposure", "Midtones (Gamma)", "Highlights", "Shadows", "Whites", "Blacks", "Temperature", "Tint (green / pink)", "Hue Shift", "Red Balance", "Green Balance", "Blue Balance", "Faded Blacks", "Split Tone", "Sharpness", "Halation (red glow)", "Lens Colour Fringe", "Vignette", "Rolling Shutter Bars", "Bar Speed", "Grain Amount"};
inline const int Neutral[COUNT] = {100, 0, 100, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 50, 0};
inline const int Low[COUNT] = {0, -100, 50, -100, -100, -100, -100, -100, -100, -100, -100, -180, -100, -100, -100, 0, -100, 0, 0, 0, 0, 0, 0, 0};
inline const int High[COUNT] = {200, 100, 150, 100, 100, 100, 100, 100, 100, 100, 100, 180, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100};

inline std::atomic<int> v[COUNT] = {100, 100};
inline std::atomic<bool> on{false}, colourGrain{false}, movingGrain{true};
inline std::atomic<int> grainSize{1};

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
    static GLint loc[COUNT], seedLoc, sizeLoc, colourLoc;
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
            "uniform float saturation, vibrance, contrast, exposure, gamma, highlights, shadows, whites, blacks, temperature, tint, hue, red, green, blue, fade, split, sharpness, halation, aberration, vignette, rolling, rollSpeed, grain;\n"
            "uniform float seed, gsize, gcolour, clock;\n"
            "const vec3 W = vec3(0.2126, 0.7152, 0.0722);\n"
            "float hash(vec2 p){ vec3 q = fract(vec3(p.xyx) * 0.1031);\n"
            "q += dot(q, q.yzx + 33.33); return fract((q.x + q.y) * q.z); }\n"
            "void main(){ vec2 px = 1.0 / vec2(textureSize(frame, 0));\n"
            "vec3 c = texture(frame, uv).rgb;\n"
            "if (aberration > 0.0) { vec2 d = (uv - 0.5) * aberration * 0.00012;\n"
            "c.r = texture(frame, uv + d).r; c.b = texture(frame, uv - d).b; }\n"
            "if (sharpness > 0.0) { vec3 around = texture(frame, uv + vec2(px.x, 0.0)).rgb + texture(frame, uv - vec2(px.x, 0.0)).rgb\n"
            "+ texture(frame, uv + vec2(0.0, px.y)).rgb + texture(frame, uv - vec2(0.0, px.y)).rgb;\n"
            "c += (c - around * 0.25) * sharpness * 0.015; }\n"
            "if (halation > 0.0) { float glow = 0.0;\n"
            "for (int i = 0; i < 12; i++) { float a = float(i) * 0.5236; float r = (i % 2 == 0) ? 6.0 : 14.0;\n"
            "vec3 s = texture(frame, uv + vec2(cos(a), sin(a)) * px * r).rgb;\n"
            "glow += smoothstep(0.75, 1.0, dot(s, W)); }\n"
            "c += vec3(1.0, 0.22, 0.08) * (glow / 12.0) * halation * 0.009; }\n"
            "c *= pow(2.0, exposure / 100.0);\n"
            "c = pow(max(c, 0.0), vec3(pow(2.0, -gamma / 100.0)));\n"
            "float l = dot(c, W);\n"
            "c += highlights * 0.0035 * smoothstep(0.45, 1.0, l);\n"
            "c += shadows * 0.0025 * (1.0 - smoothstep(0.0, 0.55, l));\n"
            "c += whites * 0.0025 * smoothstep(0.7, 1.0, l);\n"
            "c += blacks * 0.0020 * (1.0 - smoothstep(0.0, 0.3, l));\n"
            "c = (c - 0.5) * contrast / 100.0 + 0.5;\n"
            "float sat = max(max(c.r, c.g), c.b) - min(min(c.r, c.g), c.b);\n"
            "c = mix(vec3(dot(c, W)), c, 1.0 + vibrance / 100.0 * (1.0 - clamp(sat, 0.0, 1.0)));\n"
            "c = mix(vec3(dot(c, W)), c, saturation / 100.0);\n"
            "float h = radians(hue); vec3 k = vec3(0.57735);\n"
            "c = c * cos(h) + cross(k, c) * sin(h) + k * dot(k, c) * (1.0 - cos(h));\n"
            "c += vec3(0.10, 0.01, -0.10) * temperature / 100.0;\n"
            "c += vec3(0.04, -0.07, 0.04) * tint / 100.0;\n"
            "c *= 1.0 + vec3(red, green, blue) * 0.003;\n"
            "l = clamp(dot(c, W), 0.0, 1.0);\n"
            "c += mix(vec3(-0.05, 0.01, 0.07), vec3(0.07, 0.02, -0.05), l) * split / 100.0;\n"
            "c = mix(c, c * 0.84 + 0.10, fade / 100.0);\n"
            "c *= 1.0 - vignette / 100.0 * smoothstep(0.25, 0.75, distance(uv, vec2(0.5)));\n"
            "float band = smoothstep(0.35, 1.0, sin(uv.y * 25.0 + clock * rollSpeed * 0.12));\n"
            "c *= 1.0 - band * rolling * 0.0045;\n"
            "vec2 p = floor(gl_FragCoord.xy / gsize) + seed * vec2(37.0, 17.0);\n"
            "vec3 n = vec3(hash(p), hash(p + 19.19), hash(p + 47.47));\n"
            "n = mix(n.xxx, n, gcolour) - 0.5;\n"
            "c += n * grain * 0.0025 * (1.0 - 0.5 * l);\n"
            "color = vec4(clamp(c, 0.0, 1.0), 1.0); }\n";
        const GLuint vert = compile(GL_VERTEX_SHADER, vs);
        const GLuint frag = compile(GL_FRAGMENT_SHADER, fs);
        program = api.glCreateProgram();
        api.glAttachShader(program, vert);
        api.glAttachShader(program, frag);
        api.glLinkProgram(program);
        api.glDeleteShader(vert);
        api.glDeleteShader(frag);
        GLint linked = 0;
        api.glGetProgramiv(program, GL_LINK_STATUS, &linked);
        if (!linked) program = 0;
        if (program) {
            for (int i = 0; i < COUNT; ++i) loc[i] = api.glGetUniformLocation(program, Keys[i]);
            seedLoc = api.glGetUniformLocation(program, "seed");
            sizeLoc = api.glGetUniformLocation(program, "gsize");
            colourLoc = api.glGetUniformLocation(program, "gcolour");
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
        for (int i = 0; i < COUNT; ++i)
            api.glUniform1f(loc[i], static_cast<float>(v[i].load()));
        const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now().time_since_epoch()).count();
        api.glUniform1f(seedLoc, movingGrain ? static_cast<float>((ms / 42) % 97) : 0.0f);
        api.glUniform1f(api.glGetUniformLocation(program, "clock"),
            static_cast<float>(ms % 100000) / 1000.0f);
        api.glUniform1f(sizeLoc, static_cast<float>(grainSize.load()));
        api.glUniform1f(colourLoc, colourGrain ? 1.0f : 0.0f);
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

// ---- presets: saturation, contrast, exposure, highlights, shadows,
//      temperature, tint, fade, split, vignette, grain
struct Look { const char *id; const char *title; int values[COUNT]; };
inline const Look Looks[] = {
    {"vivid", "Vivid", {135, 25, 112, 0, 0, 5, 5, 0, 0, 5, 0, 0, 0, 0, 0, 0, 0, 15, 0, 0, 10, 0, 50, 0}},
    {"film", "Soft Film", {100, 0, 100, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 50, 0}},
    {"bw", "B&W", {0, 0, 122, 0, 0, 5, -5, 0, 0, 0, 0, 0, 0, 0, 0, 10, 0, 0, 0, 0, 30, 0, 50, 18}},
    {"warm", "Warm", {108, 0, 103, 4, 0, 0, 8, 0, 0, 45, 5, 0, 0, 0, 0, 8, 15, 0, 0, 0, 15, 0, 50, 0}},
    {"moody", "Dark Moody", {68, 0, 115, -28, 0, -30, -12, 0, -10, -22, -4, 0, 0, 0, 0, 14, -25, 0, 0, 0, 45, 0, 50, 12}},
    {"horror", "Horror", {55, 0, 130, -20, 0, -15, -60, 0, -35, -15, 10, 0, 0, 0, 0, 0, -20, 0, 0, 75, 70, 55, 35, 40}}};
// Approximations of each film's look, not exact emulations
inline const int StockCount = 12;
inline const char *Stocks[] = {"Gold 200", "ColorPlus 200", "Ultramax 400", "Portra 400", "Portra 160", "CineStill 800T", "Pro 400H", "Velvia 50", "Ektar 100", "Superia 400", "Tri-X 400", "HP5 Plus 400"};
inline const int StockGrain[] = {2, 2, 2, 1, 1, 2, 1, 1, 1, 2, 2, 2};
inline const int StockValues[][COUNT] = {
    {118, 0, 106, 6, 0, -10, 10, 0, 0, 38, 4, 0, 5, 0, -8, 12, 30, 0, 0, 0, 16, 0, 50, 24},
    {104, 0, 104, 2, 0, -8, 8, 0, 0, 24, 0, 0, 4, 0, -6, 18, 18, 0, 0, 0, 20, 0, 50, 34},
    {126, 18, 116, 2, 0, -6, 0, 0, 0, 10, 0, 0, 5, 0, 4, 6, 8, 0, 0, 0, 14, 0, 50, 30},
    {94, 0, 93, 10, 0, -24, 20, 0, 0, 18, 6, 0, 0, 0, 0, 20, 24, 0, 0, 0, 10, 0, 50, 12},
    {90, 0, 90, 8, 0, -26, 22, 0, 0, 10, 5, 0, 0, 0, 0, 18, 14, 0, 0, 0, 6, 0, 50, 7},
    {104, 0, 110, -6, 0, -6, 6, 0, 0, -48, 6, 0, 0, 0, 10, 10, -45, 0, 70, 0, 22, 0, 50, 28},
    {86, 0, 91, 14, 0, -20, 24, 0, 0, -12, -14, 0, 0, 0, 0, 24, -14, 0, 0, 0, 10, 0, 50, 14},
    {145, 20, 122, -4, 0, -10, -8, 0, 0, 8, 12, 0, 0, 0, 0, 0, 5, 0, 0, 0, 20, 0, 50, 5},
    {128, 0, 112, 0, 0, -8, 0, 0, 0, 8, 4, 0, 6, 0, 0, 0, 5, 20, 0, 0, 12, 0, 50, 4},
    {108, 0, 106, 2, 0, -10, 6, 0, 0, -8, -14, 0, 0, 4, 0, 10, -8, 0, 0, 0, 14, 0, 50, 26},
    {0, 0, 132, 0, 0, -5, -8, 0, 0, 0, 0, 0, 0, 0, 0, 6, 0, 0, 0, 0, 22, 0, 50, 40},
    {0, 0, 108, 5, 0, -12, 14, 0, 0, 0, 0, 0, 0, 0, 0, 14, 0, 0, 0, 0, 14, 0, 50, 30}};

using Apply = void (*)(std::string_view, const std::string &);
inline Apply host = nullptr;
inline std::mutex lock;
inline std::map<std::string, std::string> store;
inline std::string module, file;
inline std::atomic<bool> dirty{false}, restoring{false};
inline std::atomic<long long> changed{0};

inline long long now() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count();
}
inline std::string get(const std::string &key, const std::string &fallback) {
    std::lock_guard<std::mutex> guard(lock);
    auto it = store.find(key);
    return it == store.end() ? fallback : it->second;
}
inline void put(const std::string &key, const std::string &value) {
    std::lock_guard<std::mutex> guard(lock);
    store[key] = value;
}
inline void touch() { changed = now(); dirty = true; }
inline void setValue(int i, int value) {
    v[i] = value;
    put(Keys[i], std::to_string(value));
}

// Moves the sliders to the active preset, scaled by its intensity
inline void usePreset(const std::string &id) {
    for (const Look &look : Looks) {
        if (id != look.id) continue;
        if (id == "horror") { grainSize = 2; put("grainSize", "2"); }
        const int *target = look.values;
        if (id == "film") {
            int s = std::atoi(get("stock", "0").c_str());
            if (s < 0 || s >= StockCount) s = 0;
            target = StockValues[s];
            grainSize = StockGrain[s];
            put("grainSize", std::to_string(StockGrain[s]));
        }
        const int strength = std::atoi(get("int_" + id, "100").c_str());
        for (int i = 0; i < COUNT; ++i)
            setValue(i, Neutral[i] + (target[i] - Neutral[i]) * strength / 100);
        on = true;
        put("gradeOn", "true");
    }
}

// Resets only the settings of one tab
inline void resetTab(const std::string &tab) {
    if (tab == "bars") {
        if (!host) return;
        const char *defaults[][2] = {{"barSize", "120"}, {"opacity", "100"}, {"color", "#000000"},
            {"barsBlocky", "true"}, {"uiBlocky", "true"}, {"buttonOpacity", "100"}};
        for (auto &d : defaults) host(d[0], d[1]);
    } else if (tab == "color") {
        for (int i = 0; i < GRAIN; ++i) setValue(i, Neutral[i]);
    } else if (tab == "grainf") {
        setValue(GRAIN, 0);
        grainSize = 1;
        colourGrain = false;
        movingGrain = true;
        put("grainSize", "1");
        put("grainColour", "false");
        put("grainMove", "true");
    } else {
        put("int_" + tab, "100");
        if (get("active", "") == tab) usePreset(tab);
    }
}

inline void set(std::string_view name, const std::string &value) {
    const std::string key(name);
    const bool yes = value == "true" || value == "1";
    if (key.rfind("rst_", 0) == 0) {
        if (yes && !restoring) {
            resetTab(key.substr(4));
            touch();
        }
        return;
    }
    if (key == "reset") {
        {
            std::lock_guard<std::mutex> guard(lock);
            store.clear();
        }
        for (int i = 0; i < COUNT; ++i) v[i] = Neutral[i];
        on = false;
        colourGrain = false;
        movingGrain = true;
        grainSize = 1;
        touch();
        return;
    }
    put(key, value);
    for (int i = 0; i < COUNT; ++i)
        if (key == Keys[i]) v[i] = std::atoi(value.c_str());
    if (key == "gradeOn") on = yes;
    if (key == "grainColour") colourGrain = yes;
    if (key == "grainMove") movingGrain = yes;
    if (key == "grainSize") grainSize = std::atoi(value.c_str()) > 0 ? std::atoi(value.c_str()) : 1;
    if (!restoring) {
        const std::string active = get("active", "");
        if (key.rfind("use_", 0) == 0) {
            const std::string id = key.substr(4);
            for (const Look &look : Looks) put(std::string("use_") + look.id, "false");
            put(key, yes ? "true" : "false");
            if (yes) {
                put("active", id);
                usePreset(id);
            } else if (active == id) {
                put("active", "");
                for (int i = 0; i < COUNT; ++i) setValue(i, Neutral[i]);
            }
        }
        if (!active.empty() && (key == "int_" + active || (key == "stock" && active == "film")))
            usePreset(active);
    }
    touch();
}

inline const char *Words[][5] = {
    {"Bars", "Barras", "Barras", "बार", "Bilah"},
    {"Color", "Cor", "Color", "रंग", "Warna"},
    {"Grain", "Granulação", "Grano", "ग्रेन", "Butiran"},
    {"Vivid", "Vívido", "Vívido", "चटकीला", "Cerah"},
    {"Soft Film", "Filme Suave", "Película Suave", "सॉफ्ट फ़िल्म", "Film Lembut"},
    {"B&W", "P&B", "B/N", "श्वेत-श्याम", "Hitam Putih"},
    {"Warm", "Quente", "Cálido", "गर्म", "Hangat"},
    {"Dark Moody", "Sombrio", "Sombrío", "गहरा उदास", "Gelap Muram"},
    {"Horror", "Terror", "Terror", "हॉरर", "Horor"},
    {"Bar Size", "Tamanho das Barras", "Tamaño de Barras", "बार का आकार", "Ukuran Bilah"},
    {"Bar Opacity %", "Opacidade das Barras %", "Opacidad de Barras %", "बार अपारदर्शिता %", "Opasitas Bilah %"},
    {"Bar Colour", "Cor das Barras", "Color de Barras", "बार का रंग", "Warna Bilah"},
    {"Bars Font", "Fonte do BARS", "Fuente de BARS", "BARS फ़ॉन्ट", "Font BARS"},
    {"UI Font", "Fonte do UI", "Fuente de UI", "UI फ़ॉन्ट", "Font UI"},
    {"Blocky", "Pixelada", "Pixelada", "ब्लॉकी", "Kotak"},
    {"Button Opacity %", "Opacidade dos Botões %", "Opacidad de Botones %", "बटन अपारदर्शिता %", "Opasitas Tombol %"},
    {"Reset Bars", "Redefinir Barras", "Restablecer Barras", "बार रीसेट करें", "Atur Ulang Bilah"},
    {"Color Grading", "Correção de Cor", "Corrección de Color", "कलर ग्रेडिंग", "Gradasi Warna"},
    {"Saturation %", "Saturação %", "Saturación %", "संतृप्ति %", "Saturasi %"},
    {"Vibrance", "Intensidade", "Intensidad", "वाइब्रेंस", "Vibransi"},
    {"Contrast %", "Contraste %", "Contraste %", "कंट्रास्ट %", "Kontras %"},
    {"Exposure", "Exposição", "Exposición", "एक्सपोज़र", "Eksposur"},
    {"Midtones (Gamma)", "Tons Médios", "Tonos Medios", "मिडटोन", "Rona Tengah"},
    {"Highlights", "Realces", "Luces", "हाइलाइट", "Sorotan"},
    {"Shadows", "Sombras", "Sombras", "छाया", "Bayangan"},
    {"Whites", "Brancos", "Blancos", "सफ़ेद", "Putih"},
    {"Blacks", "Pretos", "Negros", "काला", "Hitam"},
    {"Temperature", "Temperatura", "Temperatura", "तापमान", "Suhu"},
    {"Tint (green / pink)", "Matiz (verde / rosa)", "Tinte (verde / rosa)", "टिंट (हरा / गुलाबी)", "Rona (hijau / merah muda)"},
    {"Hue Shift", "Mudança de Tom", "Cambio de Tono", "ह्यू बदलाव", "Geser Hue"},
    {"Red Balance", "Vermelho", "Rojo", "लाल संतुलन", "Merah"},
    {"Green Balance", "Verde", "Verde", "हरा संतुलन", "Hijau"},
    {"Blue Balance", "Azul", "Azul", "नीला संतुलन", "Biru"},
    {"Faded Blacks", "Pretos Desbotados", "Negros Lavados", "फीका काला", "Hitam Pudar"},
    {"Split Tone", "Tom Dividido", "Tono Dividido", "स्प्लिट टोन", "Split Tone"},
    {"Sharpness", "Nitidez", "Nitidez", "तीक्ष्णता", "Ketajaman"},
    {"Halation (red glow)", "Halação (brilho vermelho)", "Halación (brillo rojo)", "हैलेशन (लाल चमक)", "Halasi (pendar merah)"},
    {"Lens Colour Fringe", "Aberração Cromática", "Aberración Cromática", "क्रोमैटिक एबरेशन", "Aberasi Kromatik"},
    {"Vignette", "Vinheta", "Viñeta", "विनेट", "Vinyet"},
    {"Rolling Shutter Bars", "Faixas de Obturador", "Bandas de Obturador", "रोलिंग शटर पट्टियाँ", "Garis Rolling Shutter"},
    {"Bar Speed", "Velocidade das Faixas", "Velocidad de Bandas", "पट्टी की गति", "Kecepatan Garis"},
    {"Reset Color", "Redefinir Cor", "Restablecer Color", "रंग रीसेट करें", "Atur Ulang Warna"},
    {"Grain Amount", "Quantidade", "Cantidad", "ग्रेन मात्रा", "Jumlah Butiran"},
    {"Grain Size", "Tamanho", "Tamaño", "ग्रेन आकार", "Ukuran Butiran"},
    {"Tiny", "Fino", "Fino", "बारीक", "Halus"},
    {"Medium", "Médio", "Medio", "मध्यम", "Sedang"},
    {"Big", "Grosso", "Grueso", "बड़ा", "Besar"},
    {"Colourful Grain", "Granulação Colorida", "Grano de Color", "रंगीन ग्रेन", "Butiran Berwarna"},
    {"Moving Grain", "Granulação Animada", "Grano Animado", "चलता ग्रेन", "Butiran Bergerak"},
    {"Reset Grain", "Redefinir Granulação", "Restablecer Grano", "ग्रेन रीसेट करें", "Atur Ulang Butiran"},
    {"Use This Preset", "Usar Este Preset", "Usar Este Ajuste", "यह प्रीसेट लगाएँ", "Pakai Preset Ini"},
    {"Preset Intensity %", "Intensidade do Preset %", "Intensidad del Ajuste %", "प्रीसेट तीव्रता %", "Intensitas Preset %"},
    {"Film", "Filme", "Película", "फ़िल्म", "Film"},
    {"Reset Preset Intensity", "Redefinir Intensidade", "Restablecer Intensidad", "तीव्रता रीसेट करें", "Atur Ulang Intensitas"},
    {"Punchy colours and extra sharpness.", "Cores fortes e mais nitidez.", "Colores intensos y más nitidez.", "तेज़ रंग और अधिक तीक्ष्णता।", "Warna tajam dan detail lebih jelas."},
    {"Film looks with soft light and grain.", "Visual de filme com luz suave e grão.", "Aspecto de película con luz suave y grano.", "नरम रोशनी और ग्रेन वाला फ़िल्मी लुक।", "Tampilan film dengan cahaya lembut dan butiran."},
    {"Contrasty black and white.", "Preto e branco com contraste.", "Blanco y negro con contraste.", "कंट्रास्ट वाला श्वेत-श्याम।", "Hitam putih berkontras."},
    {"Golden evening light.", "Luz dourada de fim de tarde.", "Luz dorada del atardecer.", "सुनहरी शाम की रोशनी।", "Cahaya senja keemasan."},
    {"Cold, cloudy and dark.", "Frio, nublado e escuro.", "Frío, nublado y oscuro.", "ठंडा, बादलों वाला, अँधेरा।", "Dingin, mendung, dan gelap."},
    {"Deep shadows, colour split and rolling bars.", "Sombras fortes, cores separadas e faixas.", "Sombras profundas, color separado y bandas.", "गहरी छाया, रंग विभाजन और पट्टियाँ।", "Bayangan pekat, warna terbelah, dan garis."},
    {"Golden-yellow warmth, rich colour, 1970s summer.", "Dourado e quente, cores ricas, verão dos anos 70.", "Dorado y cálido, color rico, verano de los 70.", "सुनहरी गर्माहट, 1970 की गर्मियों जैसा।", "Hangat keemasan, nuansa musim panas 70-an."},
    {"Gritty retro warmth with strong grain.", "Retrô quente e áspero, muito grão.", "Retro cálido y áspero, mucho grano.", "खुरदरा रेट्रो लुक, अधिक ग्रेन।", "Retro hangat dan kasar, butiran kuat."},
    {"Bold primary colours for everyday snapshots.", "Cores primárias fortes para o dia a dia.", "Colores primarios vivos para el día a día.", "रोज़ की तस्वीरों के लिए गाढ़े रंग।", "Warna primer tegas untuk foto harian."},
    {"Fine grain, pastel skin tones, portrait classic.", "Grão fino, tons pastel, clássico de retrato.", "Grano fino, tonos pastel, clásico de retrato.", "बारीक ग्रेन, कोमल त्वचा रंग, पोर्ट्रेट के लिए।", "Butiran halus, warna kulit pastel, untuk potret."},
    {"Softer and cleaner than Portra 400.", "Mais suave e limpo que o Portra 400.", "Más suave y limpio que Portra 400.", "Portra 400 से नरम और साफ़।", "Lebih lembut dan bersih dari Portra 400."},
    {"Cobalt night blues and red halos around lights.", "Noite azul cobalto e halos vermelhos nas luzes.", "Noche azul cobalto y halos rojos en las luces.", "गहरी नीली रात, रोशनी पर लाल घेरा।", "Biru malam pekat, pendar merah di lampu."},
    {"Airy greens and cool pastels.", "Verdes leves e pastéis frios.", "Verdes suaves y pasteles fríos.", "हल्के हरे और ठंडे पेस्टल रंग।", "Hijau ringan dan pastel sejuk."},
    {"Very saturated landscapes.", "Paisagens muito saturadas.", "Paisajes muy saturados.", "बहुत गाढ़े रंगों वाले दृश्य।", "Pemandangan sangat jenuh."},
    {"Clean, vivid, very fine grain.", "Limpo, vívido, grão finíssimo.", "Limpio, vívido, grano muy fino.", "साफ़, चटक, बहुत बारीक ग्रेन।", "Bersih, cerah, butiran sangat halus."},
    {"Everyday film with cool greens.", "Filme do dia a dia com verdes frios.", "Película diaria con verdes fríos.", "ठंडे हरे रंग वाली आम फ़िल्म।", "Film harian dengan hijau sejuk."},
    {"Gritty, high-contrast black and white.", "P&B áspero de alto contraste.", "B/N áspero de alto contraste.", "खुरदरा, तेज़ कंट्रास्ट श्वेत-श्याम।", "Hitam putih kasar berkontras tinggi."},
    {"Soft, classic black and white.", "P&B clássico e suave.", "B/N clásico y suave.", "नरम क्लासिक श्वेत-श्याम।", "Hitam putih klasik yang lembut."}};
inline std::string tr(const std::string &text) {
    const int lang = std::atoi(get("lang", "0").c_str());
    if (lang > 0 && lang < 5)
        for (const auto &row : Words)
            if (text == row[0]) return row[lang];
    return text;
}

// Builds the folders, showing the current value of every setting
inline void publish() {
    using Type = pl::modmenu::ConfigControlTypeV2;
    pl::modmenu::ConfigSchemaBuilder schema;
    schema.category("bars", tr("Bars")).category("color", tr("Color")).category("grainf", tr("Grain"));
    for (const Look &look : Looks) schema.category(look.id, tr(look.title));
    schema.defaultCategory("bars");

    auto add = [&](const std::string &folder, const std::string &key, const char *title,
                   Type type, const std::string &def, int min = 0, int max = 0,
                   std::vector<std::pair<std::string, std::string>> options = {}) {
        pl::modmenu::ConfigNodeV2 node;
        node.id = node.key = key;
        node.category = folder;
        node.title = tr(title);
        node.type = type;
        node.defaultValue = def;
        node.currentValue = get(key, def);
        node.hasCurrentValue = true;
        if (type == Type::SliderInt) {
            node.minValue = std::to_string(min);
            node.maxValue = std::to_string(max);
        }
        if (type == Type::Choice)
            node.choiceStyle = options.size() > 4 ? pl::modmenu::ConfigChoiceStyleV2::Dropdown
                                                  : pl::modmenu::ConfigChoiceStyleV2::Segmented;
        for (auto &o : options) {
            pl::modmenu::ConfigOptionV2 option;
            option.value = o.first;
            option.label = tr(o.second);
            node.options.push_back(option);
        }
        schema.node(node);
    };
    auto slider = [&](int i) {
        add(i == GRAIN ? "grainf" : "color", Keys[i], Titles[i], Type::SliderInt,
            std::to_string(Neutral[i]), Low[i], High[i]);
    };

    auto info = [&](const std::string &folder, const std::string &id, const std::string &title,
                    const char *text) {
        pl::modmenu::ConfigNodeV2 node;
        node.id = node.key = id;
        node.category = folder;
        node.title = tr(title);
        node.description = tr(text);
        node.type = Type::Info;
        schema.node(node);
    };
    add("bars", "lang", "Language", Type::Choice, "0", 0, 0, {{"0", "English"}, {"1", "Português"},
        {"2", "Español"}, {"3", "हिन्दी"}, {"4", "Bahasa Indonesia"}});
    add("bars", "barSize", "Bar Size", Type::SliderInt, "120", 0, 400);
    add("bars", "opacity", "Bar Opacity %", Type::SliderInt, "100", 0, 100);
    add("bars", "color", "Bar Colour", Type::Color, "#000000");
    add("bars", "barsBlocky", "Bars Font", Type::Choice, "true", 0, 0, {{"true", "Blocky"}, {"false", "Sans"}});
    add("bars", "uiBlocky", "UI Font", Type::Choice, "true", 0, 0, {{"true", "Blocky"}, {"false", "Sans"}});
    add("bars", "buttonOpacity", "Button Opacity %", Type::SliderInt, "100", 10, 100);

    // A switch, because it always shows; it flips back off after resetting
    auto resetRow = [&](const std::string &tab, const char *title) {
        add(tab, "rst_" + tab, title, Type::Toggle, "false");
    };
    resetRow("bars", "Reset Bars");

    add("color", "gradeOn", "Color Grading", Type::Toggle, "false");
    for (int i = 0; i < GRAIN; ++i) slider(i);

    resetRow("color", "Reset Color");

    slider(GRAIN);
    add("grainf", "grainSize", "Grain Size", Type::Choice, "1", 0, 0, {{"1", "Tiny"}, {"2", "Medium"}, {"4", "Big"}});
    add("grainf", "grainColour", "Colourful Grain", Type::Toggle, "false");
    add("grainf", "grainMove", "Moving Grain", Type::Toggle, "true");
    resetRow("grainf", "Reset Grain");

    for (const Look &look : Looks) {
        const std::string id = look.id;
        static const char *About[] = {"Punchy colours and extra sharpness.", "Film looks with soft light and grain.", "Contrasty black and white.", "Golden evening light.", "Cold, cloudy and dark.", "Deep shadows, colour split and rolling bars."};
        info(id, "about_" + id, look.title, About[&look - Looks]);
        add(id, "use_" + id, "Use This Preset", Type::Toggle, "false");
        add(id, "int_" + id, "Preset Intensity %", Type::SliderInt, "100", 0, 100);
        if (id == "film") {
            std::vector<std::pair<std::string, std::string>> films;
            for (int i = 0; i < StockCount; ++i) films.push_back({std::to_string(i), Stocks[i]});
            add(id, "stock", "Film", Type::Choice, "0", 0, 0, films);
        }
        if (id == "film") {
            static const char *FilmText[] = {"Golden-yellow warmth, rich colour, 1970s summer.", "Gritty retro warmth with strong grain.", "Bold primary colours for everyday snapshots.", "Fine grain, pastel skin tones, portrait classic.", "Softer and cleaner than Portra 400.", "Cobalt night blues and red halos around lights.", "Airy greens and cool pastels.", "Very saturated landscapes.", "Clean, vivid, very fine grain.", "Everyday film with cool greens.", "Gritty, high-contrast black and white.", "Soft, classic black and white."};
            for (int i = 0; i < StockCount; ++i)
                info(id, "film_" + std::to_string(i), Stocks[i], FilmText[i]);
        }
        resetRow(id, "Reset Preset Intensity");
    }
    pl::modmenu::setConfigSchemaJson(module, schema.toJson());
}

inline void save() {
    std::lock_guard<std::mutex> guard(lock);
    std::ofstream out(file, std::ios::trunc);
    for (const auto &entry : store) out << entry.first << '=' << entry.second << '\n';
}

inline void start(const char *moduleId, const std::string &configDir, Apply callback) {
    module = moduleId;
    file = configDir + "/studio.txt";
    host = callback;

    std::map<std::string, std::string> saved;
    std::ifstream in(file);
    for (std::string line; std::getline(in, line);) {
        const auto eq = line.find('=');
        if (eq != std::string::npos) saved[line.substr(0, eq)] = line.substr(eq + 1);
    }
    restoring = true;
    for (const auto &entry : saved) host(entry.first, entry.second);
    restoring = false;
    dirty = false;
    publish();

    if (loadApi())
        hookHandle = pl::memory::HookHandle(
            reinterpret_cast<void *>(api.eglSwapBuffers),
            reinterpret_cast<void *>(&swapDetour),
            reinterpret_cast<void **>(&original), pl::memory::HookPriority::Normal);

    // Save and refresh the menu once the sliders have stopped moving
    std::thread([] {
        for (;;) {
            std::this_thread::sleep_for(std::chrono::milliseconds(200));
            if (dirty && now() - changed > 700) {
                dirty = false;
                save();
                publish();
            }
        }
    }).detach();
}

}  // namespace fx
