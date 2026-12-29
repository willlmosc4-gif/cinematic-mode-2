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

std::string modName;
std::string barsText = "BARS";
std::string uiText = "UI";
int buttonOpacity = 100;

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

void makeButton(const char *id, const char *name, const std::string &text,
                int keyCode, bool togglesBars) {
    const auto alpha = static_cast<std::uint32_t>(buttonOpacity * 255 / 100) << 24;
    pl::modmenu::unregisterButton(id);
    pl::modmenu::ButtonBuilder button(id, name);
    button.modId(modName)
        .moduleId(ModuleId)
        .label(text)
        .androidKeyCode(keyCode)
        .behavior(pl::modmenu::ButtonBehavior::Click)
        .styleColors(alpha | 0xC6C6C6u, alpha | 0x3C8527u, alpha | 0x1E1E1Fu)
        .textColor(alpha | 0x1E1E1Fu)
        .activeTextColor(alpha | 0xFFFFFFu);
    if (togglesBars) {
        button.onEvent([](auto, pl::modmenu::ButtonEvent event, float) {
            if (event == pl::modmenu::ButtonEvent::Click) {
                barsShown = !barsShown;
                draw();
            }
        });
    }
    button.registerButton();
}

void makeButtons() {
    makeButton(BarsButtonId, "Cinematic Bars", barsText, 0, true);
    makeButton(UiButtonId, "Hide UI", uiText, 131, false);
}

void onSetting(std::string_view key, const std::string &value) {
    if (key == "barSize") barSize = std::atoi(value.c_str());
    if (key == "opacity") opacity = std::atoi(value.c_str());
    if (key == "color") rgb = parseColor(value);
    if (key == "barsText") { barsText = value; makeButtons(); }
    if (key == "uiText") { uiText = value; makeButtons(); }
    if (key == "buttonOpacity") {
        buttonOpacity = std::atoi(value.c_str());
        makeButtons();
    }
    if (key == "reset") {
        barSize = 120;
        opacity = 100;
        rgb = 0;
        barsShown = true;
        barsText = "BARS";
        uiText = "UI";
        buttonOpacity = 100;
        makeButtons();
    }
    draw();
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
    using pl::modmenu::ConfigType;
    moduleOn = mConfig.enabled;
    modName = getSelf().getId();
    pl::modmenu::ModuleBuilder(ModuleId, "Cinematic Mode")
        .modId(modName)
        .description("Cinematic photo mode")
        .defaultEnabled(moduleOn)
        .onToggle([](auto, bool on) {
            moduleOn = on;
            draw();
        })
        .config("barSize", "Bar Size", ConfigType::SliderInt, "120", "0", "400")
        .config("opacity", "Bar Opacity %", ConfigType::SliderInt, "100", "0", "100")
        .config("color", "Bar Colour", ConfigType::Color, "#000000")
        .config("barsText", "BARS Button Text", ConfigType::Text, "BARS")
        .config("uiText", "UI Button Text", ConfigType::Text, "UI")
        .config("buttonOpacity", "Button Opacity %", ConfigType::SliderInt,
                "100", "10", "100")
        .config("reset", "Reset Settings", ConfigType::Button)
        .onConfigChanged([](auto, auto key, auto value) {
            onSetting(key, std::string(value));
        })
        .registerModule();

    makeButtons();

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
