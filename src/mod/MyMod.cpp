#include "mod/MyMod.h"

#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <thread>
#include <vector>

#include <pl/Mod.hpp>
#include <pl/ModMenu.hpp>

namespace clange_me {

namespace {
constexpr const char *ModuleId = "cinematic_mode.main";
constexpr const char *BarsButtonId = "cinematic_mode.bars";
constexpr const char *UiButtonId = "cinematic_mode.ui";
std::atomic<bool> running{false};
std::atomic<bool> moduleOn{true};
std::atomic<bool> barsShown{true};
std::atomic<int> barSize{120};
std::atomic<int> opacity{100};
std::atomic<std::uint32_t> rgb{0};

std::uint32_t parseColor(std::string s) {
    const bool hex = s.find_first_of("#xXabcdefABCDEF") != std::string::npos;
    if (!s.empty() && s[0] == '#') s.erase(0, 1);
    const long long v = std::strtoll(s.c_str(), nullptr, hex ? 16 : 10);
    return static_cast<std::uint32_t>(v) & 0x00FFFFFFu;
}

void draw() {
    std::vector<pl::modmenu::DrawCommand> commands;
    if (moduleOn && barsShown) {
        const auto screen = pl::modmenu::getHudSurfaceSize();
        const float width = screen.width > 0 ? screen.width : 2400.0f;
        const float height = screen.height > 0 ? screen.height : 1080.0f;
        const float h = static_cast<float>(barSize.load());
        const auto alpha = static_cast<std::uint32_t>(opacity.load() * 255 / 100);
        for (float y : {0.0f, height - h}) {
            pl::modmenu::DrawCommand bar;
            bar.type = pl::modmenu::DrawCommandType::RectFilled;
            bar.y = y;
            bar.w = width;
            bar.h = h;
            bar.color = (alpha << 24) | rgb.load();
            commands.push_back(bar);
        }
    }
    pl::modmenu::submitDrawCommands(ModuleId, commands);
}
}

ClangeMeMod &ClangeMeMod::instance() {
    static ClangeMeMod instance;
    return instance;
}

ClangeMeMod::ClangeMeMod() : mSelf(*ll::mod::NativeMod::current()) {}

bool ClangeMeMod::load() {
    auto &self = getSelf();
    std::error_code ec;
    std::filesystem::create_directories(self.getDataDir(), ec);
    if (ec) return false;
    std::filesystem::create_directories(self.getConfigDir(), ec);
    if (ec) return false;
    mConfigFile.emplace();
    if (!mConfigFile->load()) return false;
    mConfig = mConfigFile->value();
    return true;
}

bool ClangeMeMod::enable() {
    moduleOn = mConfig.enabled;
    pl::modmenu::ModuleBuilder(ModuleId, "Cinematic Mode")
        .modId(getSelf().getId())
        .description("Cinematic photo mode")
        .defaultEnabled(moduleOn)
        .onToggle([](auto, bool on) {
            moduleOn = on;
            draw();
        })
        .config("barSize", "Bar Size", pl::modmenu::ConfigType::SliderInt,
                "120", "0", "400")
        .config("opacity", "Opacity %", pl::modmenu::ConfigType::SliderInt,
                "100", "0", "100")
        .config("color", "Bar Colour", pl::modmenu::ConfigType::Color,
                "#000000")
        .onConfigChanged([](auto, auto key, auto value) {
            const std::string text(value);
            if (key == "barSize") barSize = std::atoi(text.c_str());
            if (key == "opacity") opacity = std::atoi(text.c_str());
            if (key == "color") rgb = parseColor(text);
            draw();
        })
        .registerModule();

    pl::modmenu::ButtonBuilder(BarsButtonId, "Cinematic Bars")
        .modId(getSelf().getId())
        .moduleId(ModuleId)
        .label("BARS")
        .behavior(pl::modmenu::ButtonBehavior::Click)
        .onEvent([](auto, pl::modmenu::ButtonEvent event, float) {
            if (event == pl::modmenu::ButtonEvent::Click) {
                barsShown = !barsShown;
                draw();
            }
        })
        .registerButton();

    // Sends the F1 key, which may hide the game's HUD
    pl::modmenu::ButtonBuilder(UiButtonId, "Hide UI")
        .modId(getSelf().getId())
        .moduleId(ModuleId)
        .label("UI")
        .androidKeyCode(131)
        .behavior(pl::modmenu::ButtonBehavior::Click)
        .registerButton();

    running = true;
    std::thread([] {
        while (running) {
            draw();
            std::this_thread::sleep_for(std::chrono::milliseconds(500));
        }
    }).detach();
    return true;
}

bool ClangeMeMod::disable() {
    running = false;
    pl::modmenu::unregisterButton(BarsButtonId);
    pl::modmenu::unregisterButton(UiButtonId);
    pl::modmenu::unregisterModule(ModuleId);
    return true;
}

bool ClangeMeMod::unload() {
    mConfigFile.reset();
    return true;
}

} // namespace clange_me
