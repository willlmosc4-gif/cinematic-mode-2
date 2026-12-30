#include "mod/MyMod.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <string_view>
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
std::filesystem::path resourceDir;

std::string barsText = "BARS";
std::string uiText = "UI";
std::string barsFont = "1"; // 0 = Blocky, 1 = Sans
std::string uiFont = "1";   // 0 = Blocky, 1 = Sans
int buttonOpacity = 100;

std::uint32_t parseColor(std::string value) {
    const bool isHex =
        (!value.empty() && value[0] == '#') ||
        value.find_first_of("abcdefABCDEF") != std::string::npos;

    if (!value.empty() && value[0] == '#') {
        value.erase(0, 1);
    }

    const long long parsed =
        std::strtoll(value.c_str(), nullptr, isHex ? 16 : 10);
    return static_cast<std::uint32_t>(parsed) & 0x00FFFFFFu;
}

std::string base64Encode(const std::vector<unsigned char> &data) {
    static constexpr char alphabet[] =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

    std::string output;
    output.reserve(((data.size() + 2) / 3) * 4);

    for (std::size_t i = 0; i < data.size(); i += 3) {
        const std::uint32_t a = data[i];
        const std::uint32_t b = (i + 1 < data.size()) ? data[i + 1] : 0;
        const std::uint32_t c = (i + 2 < data.size()) ? data[i + 2] : 0;
        const std::uint32_t triple = (a << 16) | (b << 8) | c;

        output.push_back(alphabet[(triple >> 18) & 0x3F]);
        output.push_back(alphabet[(triple >> 12) & 0x3F]);
        output.push_back(i + 1 < data.size() ? alphabet[(triple >> 6) & 0x3F] : '=');
        output.push_back(i + 2 < data.size() ? alphabet[triple & 0x3F] : '=');
    }

    return output;
}

// Wrap the supplied PNG in SVG so the opacity setting affects the complete
// artwork, not only the button's background/text colours.
std::string makePngSvgIcon(const std::string &fileName, int opacityPercent) {
    const auto path = resourceDir / fileName;
    std::ifstream input(path, std::ios::binary);
    if (!input) {
        return {};
    }

    std::vector<unsigned char> png(
        (std::istreambuf_iterator<char>(input)),
        std::istreambuf_iterator<char>());

    if (png.empty()) {
        return {};
    }

    const std::string encoded = base64Encode(png);
    const int clampedOpacity = std::clamp(opacityPercent, 0, 100);
    const float alpha = static_cast<float>(clampedOpacity) / 100.0f;

    return
        "<svg xmlns=\"http://www.w3.org/2000/svg\" "
        "xmlns:xlink=\"http://www.w3.org/1999/xlink\" "
        "width=\"1024\" height=\"1024\" viewBox=\"0 0 1024 1024\">"
        "<image x=\"0\" y=\"0\" width=\"1024\" height=\"1024\" "
        "opacity=\"" + std::to_string(alpha) + "\" "
        "href=\"data:image/png;base64," + encoded + "\" "
        "xlink:href=\"data:image/png;base64," + encoded + "\"/>"
        "</svg>";
}

void draw() {
    std::vector<pl::modmenu::DrawCommand> commands;

    if (moduleOn && barsShown) {
        const auto screen = pl::modmenu::getHudSurfaceSize();
        const float width = screen.width > 0 ? screen.width : 2400.0f;
        const float height = screen.height > 0 ? screen.height : 1080.0f;
        const float h = static_cast<float>(barSize.load());
        const auto alpha =
            static_cast<std::uint32_t>(opacity.load() * 255 / 100);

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

void makeButton(const char *id,
                const char *name,
                const std::string &label,
                const std::string &iconFile,
                int keyCode,
                bool togglesBars) {
    const auto alpha =
        static_cast<std::uint32_t>(buttonOpacity * 255 / 100) << 24;

    pl::modmenu::unregisterButton(id);

    pl::modmenu::ButtonBuilder button(id, name);
    button.modId(modName)
        .moduleId(ModuleId)
        .label(label)
        .androidKeyCode(keyCode)
        .behavior(pl::modmenu::ButtonBehavior::Click)
        .styleColors(alpha | 0xC6C6C6u,
                     alpha | 0x3C8527u,
                     alpha | 0x1E1E1Fu)
        .textColor(alpha | 0x1E1E1Fu)
        .activeTextColor(alpha | 0xFFFFFFu);

    const std::string svgIcon = makePngSvgIcon(iconFile, buttonOpacity);
    if (!svgIcon.empty()) {
        button.svgIcon(svgIcon, true);
    }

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
    const std::string barsIcon =
        (barsFont == "0") ? "bars_blocky.png" : "bars_sans.png";
    const std::string uiIcon =
        (uiFont == "0") ? "ui_blocky.png" : "ui_sans.png";

    makeButton(BarsButtonId, "Cinematic Bars", barsText,
               barsIcon, 0, true);
    makeButton(UiButtonId, "Hide UI", uiText,
               uiIcon, 131, false);
}

void onSetting(std::string_view key, const std::string &value) {
    if (key == "barSize") {
        barSize = std::clamp(std::atoi(value.c_str()), 0, 400);
    } else if (key == "opacity") {
        opacity = std::clamp(std::atoi(value.c_str()), 0, 100);
    } else if (key == "color") {
        rgb = parseColor(value);
    } else if (key == "barsText") {
        barsText = value;
        makeButtons();
    } else if (key == "uiText") {
        uiText = value;
        makeButtons();
    } else if (key == "barsFont") {
        barsFont = value;
        makeButtons();
    } else if (key == "uiFont") {
        uiFont = value;
        makeButtons();
    } else if (key == "buttonOpacity") {
        buttonOpacity = std::clamp(std::atoi(value.c_str()), 0, 100);
        makeButtons();
    } else if (key == "reset") {
        barSize = 120;
        opacity = 100;
        rgb = 0;
        barsShown = true;
        barsText = "BARS";
        uiText = "UI";
        barsFont = "1";
        uiFont = "1";
        buttonOpacity = 100;
        makeButtons();
    }

    draw();
}
} // namespace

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

    resourceDir = self.getResourceDir();

    mConfigFile.emplace();
    if (!mConfigFile->load()) return false;
    mConfig = mConfigFile->value();
    return true;
}

bool ClangeMeMod::enable() {
    using pl::modmenu::ConfigType;

    moduleOn = mConfig.enabled;
    modName = getSelf().getId();
    resourceDir = getSelf().getResourceDir();

    const bool registered =
        pl::modmenu::ModuleBuilder(ModuleId, "Cinematic Mode")
            .modId(modName)
            .description("Cinematic photo mode")
            .defaultEnabled(moduleOn)
            .onToggle([](auto, bool on) {
                moduleOn = on;
                draw();
            })
            .config("barSize", "Bar Size", ConfigType::SliderInt,
                    "120", "0", "400")
            .config("opacity", "Bar Opacity %", ConfigType::SliderInt,
                    "100", "0", "100")
            .config("color", "Bar Colour", ConfigType::Color, "#000000")
            .config("barsText", "BARS Button Text", ConfigType::Text, "BARS")
            .config("uiText", "UI Button Text", ConfigType::Text, "UI")
            .config("barsFont", "Bars Font", ConfigType::Radio,
                    "1", "Blocky,Sans")
            .config("uiFont", "UI Font", ConfigType::Radio,
                    "1", "Blocky,Sans")
            .config("buttonOpacity", "Button Opacity %", ConfigType::SliderInt,
                    "100", "0", "100")
            .config("reset", "Reset Settings", ConfigType::Button)
            .onConfigChanged([](auto, auto key, auto value) {
                onSetting(key, std::string(value));
            })
            .registerModule();

    if (!registered) {
        getSelf().getLogger().error("Failed to register Cinematic Mode module");
        return false;
    }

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
