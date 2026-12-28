#include "../includes/PCH.h"

#include "../includes/FollowerStatsMenu.h"
#include "../includes/FollowerPicker.h"
#include "../includes/FollowerProgress.h"

#include <ShlObj.h>

namespace FollowerSkillsMenu {

    static std::filesystem::path LogFilePath() {
        wchar_t* documentsFolder = nullptr;
        SHGetKnownFolderPath(FOLDERID_Documents, 0, nullptr, &documentsFolder);
        auto path = std::filesystem::path(documentsFolder);
        CoTaskMemFree(documentsFolder);

        path /= "My Games/Skyrim Special Edition/SKSE/FollowerSkillsMenu.log";
        return path;
    }

    static void StartLogFile() {
        const auto path = LogFilePath();
        std::filesystem::create_directories(path.parent_path());

        const bool wipeOnStart = true;
        auto logFile = std::make_shared<spdlog::sinks::basic_file_sink_mt>(path.string(), wipeOnStart);
        auto log     = std::make_shared<spdlog::logger>("global log", std::move(logFile));

        //  Flush log  incase game crashes
        log->set_level(spdlog::level::info);
        log->flush_on(spdlog::level::info);

        spdlog::set_default_logger(std::move(log));
    }

    static void OnGameStage(SKSE::MessagingInterface::Message* stage) {
        switch (stage->type) {
            case SKSE::MessagingInterface::kInputLoaded:
                FollowerStatsMenu::RegisterCloseWatcher();
                break;

            case SKSE::MessagingInterface::kDataLoaded:
                FollowerPicker::RegisterCastWatcher();
                break;

            // Saves from before the mod was installed lack the power
            case SKSE::MessagingInterface::kPostLoadGame:
            case SKSE::MessagingInterface::kNewGame:
                FollowerPicker::GivePowerToPlayer();
                break;

            default:
                break;
        }
    }
}

extern "C" DLLEXPORT bool SKSEPlugin_Load(const SKSE::LoadInterface* a_skse) {
    using namespace FollowerSkillsMenu;

    SKSE::Init(a_skse);
    StartLogFile();

    FollowerProgress::RegisterSerialization();
    FollowerStatsMenu::Install();

    if (auto* messaging = SKSE::GetMessagingInterface()) {
        messaging->RegisterListener(OnGameStage);
    }

    logger::info("Follower Skills Menu loaded");
    return true;
}
