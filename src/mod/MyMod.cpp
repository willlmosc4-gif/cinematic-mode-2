#include "mod/MyMod.h"

#include <array>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <vector>

#include <pl/Mod.hpp>
#include <pl/ModMenu.hpp>

namespace clange_me {

namespace {
constexpr const char *ModuleId = "cinematic_mode.main";
constexpr const char *BlackId = "cinematic_mode.black";
constexpr float ScreenHeight = 1080.0f;
bool barsOn = true;
int barSize = 120;

void draw() {
    std::vector<pl::modmenu::DrawCommand> commands;
    if (barsOn) {
        const float h = static_cast<float>(barSize);
        commands.push_back({.type = pl::modmenu::DrawCommandType::Image,
                            .x = 0.0f, .y = 0.0f, .w = 3000.0f, .h = h,
                            .imageId = BlackId});
        commands.push_back({.type = pl::modmenu::DrawCommandType::Image,
                            .x = 0.0f, .y = ScreenHeight - h, .w = 3000.0f, .h = h,
                            .imageId = BlackId});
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
    static const std::array<unsigned char, 4> black{0, 0, 0, 255};
    pl::modmenu::registerImage(BlackId, black, 1, 1);
    barsOn = mConfig.enabled;
    pl::modmenu::ModuleBuilder(ModuleId, "Cinematic Mode")
        .modId(getSelf().getId())
        .description("Cinematic photo mode")
        .defaultEnabled(barsOn)
        .onToggle([](auto, bool on) {
            barsOn = on;
            draw();
        })
        .config("barSize", "Bar Size", pl::modmenu::ConfigType::SliderInt,
                "120", "0", "300")
        .onConfigChanged([](auto, auto, auto value) {
            barSize = std::atoi(std::string(value).c_str());
            draw();
        })
        .registerModule();
    draw();
    return true;
}

bool ClangeMeMod::disable() {
    pl::modmenu::unregisterModule(ModuleId);
    return true;
}

bool ClangeMeMod::unload() {
    mConfigFile.reset();
    return true;
}

} // namespace clange_me
