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

// The values the shader uses, in this order
enum { SAT, CON, EXPO, HIGH, SHAD, TEMP, TINT, FADE, SPLIT, VIG, GRAIN, COUNT };
inline const char *Keys[COUNT] = {"saturation", "contrast", "exposure", "highlights",
    "shadows", "temperature", "tint", "fade", "split", "vignette", "grain"};
inline const char *Titles[COUNT] = {"Saturation %", "Contrast %", "Exposure", "Highlights",
    "Shadows", "Temperature", "Tint (green / pink)", "Faded Blacks", "Split Tone",
    "Vignette", "Grain Amount"};
inline const int Neutral[COUNT] = {100, 100, 0, 0, 0, 0, 0, 0, 0, 0, 0};
inline const int Low[COUNT] = {0, 50, -100, -100, -100, -100, -100, 0, -100, 0, 0};
inline const int High[COUNT] = {200, 150, 100, 100, 100, 100, 100, 100, 100, 100, 100};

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
            "uniform float saturation, contrast, exposure, highlights, shadows, temperature;\n"
            "uniform float tint, fade, split, vignette, grain, seed, gsize, gcolour;\n"
            "const vec3 W = vec3(0.2126, 0.7152, 0.0722);\n"
            "float hash(vec2 p){ vec3 q = fract(vec3(p.xyx) * 0.1031);\n"
            "q += dot(q, q.yzx + 33.33); return fract((q.x + q.y) * q.z); }\n"
            "void main(){ vec3 c = texture(frame, uv).rgb;\n"
            "c *= pow(2.0, exposure / 100.0);\n"
            "float l = dot(c, W);\n"
            "c += highlights * 0.0035 * smoothstep(0.45, 1.0, l);\n"
            "c += shadows * 0.0025 * (1.0 - smoothstep(0.0, 0.55, l));\n"
            "c = (c - 0.5) * contrast / 100.0 + 0.5;\n"
            "c = mix(vec3(dot(c, W)), c, saturation / 100.0);\n"
            "c += vec3(0.10, 0.01, -0.10) * temperature / 100.0;\n"
            "c += vec3(0.04, -0.07, 0.04) * tint / 100.0;\n"
            "l = clamp(dot(c, W), 0.0, 1.0);\n"
            "c += mix(vec3(-0.05, 0.01, 0.07), vec3(0.07, 0.02, -0.05), l) * split / 100.0;\n"
            "c = mix(c, c * 0.84 + 0.10, fade / 100.0);\n"
            "c *= 1.0 - vignette / 100.0 * smoothstep(0.25, 0.75, distance(uv, vec2(0.5)));\n"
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
    {"vivid", "Vivid",       {140, 112,   0,   5,   5,   5,  0,  0,  0, 10,  0}},
    {"film",  "Soft Film",   {100, 100,   0,   0,   0,   0,  0,  0,  0,  0,  0}},
    {"bw",    "B&W",         {  0, 122,   0,   5,  -5,   0,  0, 10,  0, 30, 18}},
    {"warm",  "Warm",        {108, 103,   4,   0,   8,  45,  5,  8, 15, 15,  0}},
    {"moody", "Dark Moody",  { 68, 115, -28, -30, -12, -22, -4, 14, -25, 45, 12}}};
// Approximations of each film's look, not exact emulations
inline const char *Stocks[] = {"Portra 400", "Portra 160", "Pro 400H", "Velvia"};
inline const int StockValues[4][COUNT] = {
    { 94,  94,  8, -22, 18,  20,   6, 22,  28, 14, 22},
    { 90,  90, 10, -25, 22,  10,   5, 20,  16,  8, 10},
    { 86,  91, 14, -20, 24, -12, -14, 24, -14, 10, 16},
    {145, 122, -4, -10, -8,   8,  12,  0,   5, 20,  8}};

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
        const int *target = look.values;
        if (id == "film") {
            int s = std::atoi(get("stock", "0").c_str());
            target = StockValues[(s >= 0 && s < 4) ? s : 0];
        }
        const int strength = std::atoi(get("int_" + id, "100").c_str());
        for (int i = 0; i < COUNT; ++i)
            setValue(i, Neutral[i] + (target[i] - Neutral[i]) * strength / 100);
        on = true;
        put("gradeOn", "true");
    }
}

inline void set(std::string_view name, const std::string &value) {
    const std::string key(name);
    const bool yes = value == "true" || value == "1";
    if (key == "resetAll") {
        if (yes && !restoring && host) host("reset", "");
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

// Builds the folders, showing the current value of every setting
inline void publish() {
    using Type = pl::modmenu::ConfigControlTypeV2;
    pl::modmenu::ConfigSchemaBuilder schema;
    schema.category("bars", "Bars").category("color", "Color").category("grainf", "Grain");
    for (const Look &look : Looks) schema.category(look.id, look.title);
    schema.category("resetf", "Reset").defaultCategory("bars");

    auto add = [&](const std::string &folder, const std::string &key, const char *title,
                   Type type, const std::string &def, int min = 0, int max = 0,
                   std::vector<std::pair<std::string, std::string>> options = {}) {
        pl::modmenu::ConfigNodeV2 node;
        node.id = node.key = key;
        node.category = folder;
        node.title = title;
        node.type = type;
        node.defaultValue = def;
        node.currentValue = get(key, def);
        node.hasCurrentValue = true;
        if (type == Type::SliderInt) {
            node.minValue = std::to_string(min);
            node.maxValue = std::to_string(max);
        }
        if (type == Type::Choice) node.choiceStyle = pl::modmenu::ConfigChoiceStyleV2::Segmented;
        for (auto &o : options) {
            pl::modmenu::ConfigOptionV2 option;
            option.value = o.first;
            option.label = o.second;
            node.options.push_back(option);
        }
        schema.node(node);
    };
    auto slider = [&](int i) {
        add(i == GRAIN ? "grainf" : "color", Keys[i], Titles[i], Type::SliderInt,
            std::to_string(Neutral[i]), Low[i], High[i]);
    };

    add("bars", "barSize", "Bar Size", Type::SliderInt, "120", 0, 400);
    add("bars", "opacity", "Bar Opacity %", Type::SliderInt, "100", 0, 100);
    add("bars", "color", "Bar Colour", Type::Color, "#000000");
    add("bars", "barsBlocky", "Bars Font", Type::Choice, "true", 0, 0, {{"true", "Blocky"}, {"false", "Sans"}});
    add("bars", "uiBlocky", "UI Font", Type::Choice, "true", 0, 0, {{"true", "Blocky"}, {"false", "Sans"}});
    add("bars", "buttonOpacity", "Button Opacity %", Type::SliderInt, "100", 10, 100);

    add("color", "gradeOn", "Color Grading", Type::Toggle, "false");
    for (int i = 0; i < GRAIN; ++i) slider(i);

    slider(GRAIN);
    add("grainf", "grainSize", "Grain Size", Type::Choice, "1", 0, 0, {{"1", "Tiny"}, {"2", "Medium"}, {"4", "Big"}});
    add("grainf", "grainColour", "Colourful Grain", Type::Toggle, "false");
    add("grainf", "grainMove", "Moving Grain", Type::Toggle, "true");

    for (const Look &look : Looks) {
        const std::string id = look.id;
        add(id, "use_" + id, "Use This Preset", Type::Toggle, "false");
        add(id, "int_" + id, "Intensity %", Type::SliderInt, "100", 0, 100);
        if (id == "film")
            add(id, "stock", "Film", Type::Choice, "0", 0, 0,
                {{"0", Stocks[0]}, {"1", Stocks[1]}, {"2", Stocks[2]}, {"3", Stocks[3]}});
    }
    // A switch, because it always shows; it flips back off after resetting
    add("resetf", "resetAll", "Reset All Settings", Type::Toggle, "false");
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
