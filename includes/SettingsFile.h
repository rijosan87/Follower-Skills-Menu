#pragma once

#include <filesystem>

namespace FollowerSkillsMenu {

    inline std::filesystem::path SettingsFilePath() {
        const auto gameFolder = std::filesystem::path(REL::Module::get().filePath().data()).parent_path();
        return gameFolder / L"Data/SKSE/Plugins/FollowerSkillsMenu.ini";
    }
}
