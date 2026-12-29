#include "mod/MyMod.h"

#include <atomic>
#include <chrono>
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
std::atomic<bool> running{false};
std::atomic<bool> barsOn{true};
std::atomic<int> barSize{120};

void draw() {
    std::vector<pl::modmenu::DrawCommand> commands;
    if (barsOn) {
        const auto screen = pl::modmenu::getHudSurfaceSize();
        const float width = screen.width > 0 ? screen.width : 2400.0f;
        const float height = screen.height > 0 ? screen.height : 1080.0f;
        const float h = static_cast<float>(barSize.load());
        for (float y : {0.0f, height - h}) {
            pl::modmenu::DrawCommand bar;
            bar.type = pl::modmenu::DrawCommandType::RectFilled;
            bar.x = 0.0f;
            bar.y = y;
            bar.w = width;
            bar.h = h;
            bar.color = 0xFF000000;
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
                "120", "0", "400")
        .onConfigChanged([](auto, auto key, auto value) {
            if (key == "barSize") {
                barSize = std::atoi(std::string(value).c_str());
                draw();
            }
        })
        .registerModule();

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
    pl::modmenu::unregisterModule(ModuleId);
    return true;
}

bool ClangeMeMod::unload() {
    mConfigFile.reset();
    return true;
}

} // namespace clange_me
