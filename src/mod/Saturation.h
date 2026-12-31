#pragma once
// Saturation post-process: repaints each finished frame through a small shader.

#include <atomic>
#include <cstdlib>
#include <string>

#include <dlfcn.h>
#include <EGL/egl.h>
#include <GLES3/gl3.h>

#include <pl/ModMenu.hpp>
#include <pl/memory/Hook.hpp>

namespace saturation {

inline constexpr const char *Id = "cinematic_mode.saturation";
inline std::atomic<bool> on{false};
inline std::atomic<int> amount{100};  // 0 = grey, 100 = normal, 200 = strong

#define SAT_FN(n) decltype(&::n) n = nullptr;
#define SAT_GL(X) \
    X(glGetIntegerv) X(glGetBooleanv) X(glIsEnabled) X(glEnable) X(glDisable) \
    X(glActiveTexture) X(glBindTexture) X(glGenTextures) X(glTexImage2D) \
    X(glTexParameteri) X(glCopyTexSubImage2D) X(glBindFramebuffer) \
    X(glBindSampler) X(glViewport) X(glColorMask) X(glUseProgram) \
    X(glGenVertexArrays) X(glBindVertexArray) X(glDrawArrays) \
    X(glCreateShader) X(glShaderSource) X(glCompileShader) X(glCreateProgram) \
    X(glAttachShader) X(glLinkProgram) X(glGetProgramiv) X(glDeleteShader) \
    X(glGetUniformLocation) X(glUniform1f) X(glUniform1i) X(glGetUniformiv) \
    X(glGetUniformfv)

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
    static GLint amountLoc = -1;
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
            "precision mediump float;\n"
            "in vec2 uv; out vec4 color;\n"
            "uniform sampler2D frame; uniform float amount;\n"
            "void main(){ vec3 c = texture(frame, uv).rgb;\n"
            "float grey = dot(c, vec3(0.2126, 0.7152, 0.0722));\n"
            "color = vec4(clamp(mix(vec3(grey), c, amount), 0.0, 1.0), 1.0); }\n";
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
        amountLoc = program ? api.glGetUniformLocation(program, "amount") : -1;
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
        api.glUniform1f(amountLoc, amount.load() / 100.0f);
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
    if (on && amount != 100 && api.eglGetCurrentContext() != EGL_NO_CONTEXT) {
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

// Adds its own "Saturation" entry to the Mod Menu
inline void start(const std::string &modId) {
    if (!loadApi()) return;
    hookHandle = pl::memory::HookHandle(
        reinterpret_cast<void *>(api.eglSwapBuffers),
        reinterpret_cast<void *>(&swapDetour),
        reinterpret_cast<void **>(&original), pl::memory::HookPriority::Normal);
    if (!hookHandle.installed()) return;
    pl::modmenu::ModuleBuilder(Id, "Saturation")
        .modId(modId)
        .description("Colour strength (100 = normal)")
        .defaultEnabled(false)
        .onToggle([](auto, bool enabled) { on = enabled; })
        .config("amount", "Saturation %", pl::modmenu::ConfigType::SliderInt,
                "100", "0", "200")
        .onConfigChanged([](auto, auto, auto value) {
            amount = std::atoi(std::string(value).c_str());
        })
        .registerModule();
}

}  // namespace saturation
