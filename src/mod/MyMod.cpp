#include "mod/MyMod.h"

#include <filesystem>
#include <string_view>

#include <pl/Mod.hpp>
#include <pl/ModMenu.hpp>

namespace clange_me {

namespace {
constexpr const char *ModuleId = "cinematic_mode.main";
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
    bool ok = pl::modmenu::ModuleBuilder(ModuleId, "Cinematic Mode")
                  .modId(getSelf().getId())
                  .description("Cinematic photo mode")
                  .defaultEnabled(mConfig.enabled)
                  .onToggle([](std::string_view, bool) {})
                  .registerModule();
    if (!ok) getSelf().getLogger().warn("Mod Menu registration failed");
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
