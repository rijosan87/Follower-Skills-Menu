#include "../includes/PCH.h"

#include "../includes/SettingsFile.h"
#include "../includes/Translation.h"
#include "../includes/VersionNotice.h"

#include <Windows.h>

#include <thread>

namespace FollowerSkillsMenu::VersionNotice {

    namespace {

        constexpr auto messageDelay = 3s;
        bool shown = false;

        std::wstring CurrentVersionWide() {
            const auto version = CurrentVersion();
            return {version.begin(), version.end()};
        }

        bool AlreadySeen() {
            wchar_t seen[32]{};
            GetPrivateProfileStringW(L"General", L"LastSeenVersion", L"", seen, static_cast<DWORD>(std::size(seen)),
                                     SettingsFilePath().c_str());
            return CurrentVersionWide() == seen;
        }

        void RememberVersion() {
            const auto version = CurrentVersionWide();
            if (!WritePrivateProfileStringW(L"General", L"LastSeenVersion", version.c_str(), SettingsFilePath().c_str())) {
                logger::warn("[FSM] could not save LastSeenVersion, the installed message will show again");
            }
        }

        void ShowOnce() {
            auto* ui = RE::UI::GetSingleton();
            if (shown || !ui) return;
            if (ui->IsMenuOpen(RE::MainMenu::MENU_NAME) || ui->IsMenuOpen(RE::LoadingMenu::MENU_NAME)) return;

            shown = true;
            const auto text = Translated("$FSM_Installed", "Follower Skills Menu installed") + " v" + CurrentVersion();
            RE::SendHUDMessage::ShowHUDMessage(text.c_str());
            RememberVersion();
            logger::info("[FSM] installed message shown for v{}", CurrentVersion());
        }

        class LoadingScreenWatcher : public RE::BSTEventSink<RE::MenuOpenCloseEvent> {
        public:
            static LoadingScreenWatcher* GetSingleton() {
                static LoadingScreenWatcher watcher;
                return &watcher;
            }

            RE::BSEventNotifyControl ProcessEvent(const RE::MenuOpenCloseEvent* a_event,
                                                  RE::BSTEventSource<RE::MenuOpenCloseEvent>*) override {
                const bool loadingEnded = a_event && !a_event->opening && a_event->menuName == RE::LoadingMenu::MENU_NAME;
                if (loadingEnded && !shown) {
                    // Messages sent during the fade in are lost, so wait a little
                    std::thread([] {
                        std::this_thread::sleep_for(messageDelay);
                        SKSE::GetTaskInterface()->AddTask(ShowOnce);
                    }).detach();
                }
                return RE::BSEventNotifyControl::kContinue;
            }
        };
    }

    std::string CurrentVersion() {
        const auto* plugin = SKSE::PluginDeclaration::GetSingleton();
        if (!plugin) return "unknown";
        const auto version = plugin->GetVersion();
        auto text = std::format("{}.{}.{}", version.major(), version.minor(), version.patch());
        if (version.build() != 0) text += std::format(".{}", version.build());
        return text;
    }

    void Register() {
        if (AlreadySeen()) return;
        if (auto* ui = RE::UI::GetSingleton()) ui->AddEventSink<RE::MenuOpenCloseEvent>(LoadingScreenWatcher::GetSingleton());
    }
}
