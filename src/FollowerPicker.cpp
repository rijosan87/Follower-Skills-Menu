#include "../includes/PCH.h"

#include "../includes/FollowerPicker.h"
#include "../includes/FollowerStatsMenu.h"
#include "../includes/SettingsFile.h"
#include "../includes/Translation.h"

#include <Windows.h>

#include <atomic>
#include <fstream>

namespace FollowerSkillsMenu::FollowerPicker {

    namespace {

        constexpr std::string_view pluginName = "FollowerSkillsMenu.esp";
        constexpr RE::FormID powerLocalID = 0x800;
        constexpr RE::FormID dialogueTopicLocalID = 0x804;
        constexpr RE::FormID dialogueLineLocalID = 0x805;
        constexpr std::size_t kMaxFollowerButtons = 8;

        RE::SpellItem* Power() {
            auto* data = RE::TESDataHandler::GetSingleton();
            return data ? data->LookupForm<RE::SpellItem>(powerLocalID, pluginName) : nullptr;
        }

        bool IsHorse(RE::Actor* a_actor) {
            auto* base = a_actor->GetActorBase();
            auto* race = base ? base->GetRace() : nullptr;
            const char* editorID = race ? race->GetFormEditorID() : nullptr;
            return editorID && std::string_view{editorID} == "HorseRace";
        }

        std::vector<RE::ActorHandle> CurrentFollowers() {
            std::vector<RE::ActorHandle> followers;
            auto* processLists = RE::ProcessLists::GetSingleton();
            if (!processLists) return followers;
            for (auto& handle : processLists->highActorHandles) {
                auto actor = handle.get();
                if (!actor || !actor->IsPlayerTeammate() || actor->IsDead()) continue;
                if (actor->IsSummoned() || actor->IsCommandedActor() || IsHorse(actor.get())) continue;
                followers.push_back(handle);
                if (followers.size() == kMaxFollowerButtons) break;
            }
            return followers;
        }

        // One button per follower, the last one is Cancel
        class FollowerChoice : public RE::IMessageBoxCallback {
        public:
            explicit FollowerChoice(std::vector<RE::ActorHandle> a_followers) : followers(std::move(a_followers)) {}

            void Run(std::uint8_t a_button) override {
                if (a_button >= followers.size()) return;
                const auto chosen = followers[a_button];
                // The message box answers from the UI thread, open the menu on the main one
                SKSE::GetTaskInterface()->AddTask([chosen] {
                    if (auto actor = chosen.get()) FollowerStatsMenu::OpenSkillsMenuFor(actor.get());
                });
            }

        private:
            std::vector<RE::ActorHandle> followers;
        };

        void ShowFollowerList() {
            auto followers = CurrentFollowers();
            if (followers.empty()) {
                RE::SendHUDMessage::ShowHUDMessage(Translated("$FSM_NoFollowers", "No followers nearby").c_str(), nullptr, false);
                return;
            }

            RE::BSString question{Translated("$FSM_WhoseSkills", "Whose skills?").c_str()};
            RE::BSTArray<RE::BSString> buttons;
            for (const auto& handle : followers) {
                auto actor = handle.get();
                buttons.push_back(RE::BSString{actor ? actor->GetName() : "?"});
            }
            buttons.push_back(RE::BSString{Translated("$FSM_Cancel", "Cancel").c_str()});

            RE::BSTSmartPointer<RE::IMessageBoxCallback> callback{new FollowerChoice(std::move(followers))};
            RE::MessageBoxMenu::Create(question, callback, 0, 25, 4, buttons);
        }

        class PowerCastWatcher : public RE::BSTEventSink<RE::TESSpellCastEvent> {
        public:
            static PowerCastWatcher* GetSingleton() {
                static PowerCastWatcher watcher;
                return &watcher;
            }

            RE::BSEventNotifyControl ProcessEvent(const RE::TESSpellCastEvent* a_event,
                                                  RE::BSTEventSource<RE::TESSpellCastEvent>*) override {
                auto* power = Power();
                const bool ourPowerCastByPlayer = a_event && power && a_event->spell == power->GetFormID() &&
                                                  a_event->object && a_event->object->IsPlayerRef();
                if (ourPowerCastByPlayer) ShowFollowerList();
                return RE::BSEventNotifyControl::kContinue;
            }
        };

        void TranslateName(RE::TESFullName* a_named, const char* a_key) {
            if (!a_named) return;
            const std::string espText = a_named->GetFullName();
            a_named->fullName = Translated(a_key, espText);
            logger::info("[FSM] {} is {}", a_key, a_named->GetFullName());
        }

        // Not shipped, a mod update would reset the player's hotkey
        constexpr std::string_view defaultSettings = R"(; Follower Skills Menu
; The hotkey can also be set in game with SKSE Menu Framework.
; Restart the game after a change in this file.

[Hotkey]
; Opens the list of followers nearby. 0 is off.
; Common keys: F6 = 64, F7 = 65, F8 = 66, F9 = 67, F10 = 68, K = 37, L = 38, Numpad 5 = 76
; Mouse 4 = 259, Mouse 5 = 260. Other keys: search "Skyrim input script key codes", decimal number.
Key = 0

; Key to hold down with it. 0 = none, 1 = Alt, 2 = Ctrl, 3 = Shift
Modifier = 0
)";

        void CreateSettingsFileIfMissing() {
            const auto path = SettingsFilePath();
            std::error_code error;
            if (std::filesystem::exists(path, error)) return;
            std::ofstream file(path);
            file << defaultSettings;
            file.close();
            if (file) logger::info("[FSM] created FollowerSkillsMenu.ini");
            else logger::warn("[FSM] could not create FollowerSkillsMenu.ini");
        }

        // Atomic because the settings page changes them from the render thread
        std::atomic<std::uint32_t> hotkey = 0;
        std::atomic<std::uint32_t> hotkeyModifier = 0;

        std::uint32_t UnifiedKeyCode(const RE::ButtonEvent& a_button) {
            const auto code = a_button.GetIDCode();
            switch (a_button.GetDevice()) {
                case RE::INPUT_DEVICE::kKeyboard: return code;
                case RE::INPUT_DEVICE::kMouse: return code + SKSE::InputMap::kMacro_MouseButtonOffset;
                case RE::INPUT_DEVICE::kGamepad: return SKSE::InputMap::GamepadMaskToKeycode(code);
                default: return 0;
            }
        }

        bool ModifierMatches() {
            const auto held = [](int a_key) { return (GetAsyncKeyState(a_key) & 0x8000) != 0; };
            return held(VK_MENU) == (hotkeyModifier == 1) && held(VK_CONTROL) == (hotkeyModifier == 2) &&
                   held(VK_SHIFT) == (hotkeyModifier == 3);
        }

        bool PlayerIsInControl() {
            auto* ui = RE::UI::GetSingleton();
            auto* controls = RE::ControlMap::GetSingleton();
            if (!ui || !controls || ui->GameIsPaused() || ui->IsMenuOpen(RE::DialogueMenu::MENU_NAME)) return false;
            const auto& state = controls->GetRuntimeData();
            const bool gameplayOnTop = !state.contextPriorityStack.empty() &&
                                       state.contextPriorityStack.back() == RE::UserEvents::INPUT_CONTEXT_ID::kGameplay;
            return gameplayOnTop && state.textEntryCount <= 0 && controls->IsMovementControlsEnabled();
        }

        class HotkeyWatcher : public RE::BSTEventSink<RE::InputEvent*> {
        public:
            static HotkeyWatcher* GetSingleton() {
                static HotkeyWatcher watcher;
                return &watcher;
            }

            RE::BSEventNotifyControl ProcessEvent(RE::InputEvent* const* a_events,
                                                  RE::BSTEventSource<RE::InputEvent*>*) override {
                if (hotkey == 0) return RE::BSEventNotifyControl::kContinue;
                for (auto* event = a_events ? *a_events : nullptr; event; event = event->next) {
                    const auto* button = event->AsButtonEvent();
                    if (!button || !button->IsDown() || UnifiedKeyCode(*button) != hotkey) continue;
                    if (ModifierMatches() && PlayerIsInControl()) {
                        SKSE::GetTaskInterface()->AddTask(ShowFollowerList);
                    }
                }
                return RE::BSEventNotifyControl::kContinue;
            }
        };

        RE::ActorHandle askedFollower;

        void OpenAskedFollower() {
            const auto chosen = std::exchange(askedFollower, RE::ActorHandle{});
            SKSE::GetTaskInterface()->AddTask([chosen] {
                if (auto actor = chosen.get()) FollowerStatsMenu::OpenSkillsMenuFor(actor.get());
            });
        }

        bool DialogueIsOpen() {
            auto* ui = RE::UI::GetSingleton();
            return ui && ui->IsMenuOpen(RE::DialogueMenu::MENU_NAME);
        }

        class DialogueLineWatcher : public RE::BSTEventSink<RE::TESTopicInfoEvent>,
                                    public RE::BSTEventSink<RE::MenuOpenCloseEvent> {
        public:
            static DialogueLineWatcher* GetSingleton() {
                static DialogueLineWatcher watcher;
                return &watcher;
            }

            RE::BSEventNotifyControl ProcessEvent(const RE::TESTopicInfoEvent* a_event,
                                                  RE::BSTEventSource<RE::TESTopicInfoEvent>*) override {
                using Phase = RE::TESTopicInfoEvent::TopicInfoEventType;
                const bool ourLineStarted = a_event && a_event->topicInfoFormID == lineID &&
                                            a_event->type.get() == Phase::kTopicBegin;
                auto* follower = ourLineStarted && a_event->speakerRef ? a_event->speakerRef->As<RE::Actor>() : nullptr;
                if (follower) {
                    logger::info("[FSM] {} was asked for their skills", follower->GetName());
                    askedFollower = follower->GetHandle();
                    if (!DialogueIsOpen()) OpenAskedFollower();
                }
                return RE::BSEventNotifyControl::kContinue;
            }

            RE::BSEventNotifyControl ProcessEvent(const RE::MenuOpenCloseEvent* a_event,
                                                  RE::BSTEventSource<RE::MenuOpenCloseEvent>*) override {
                // The skills menu has to wait until the dialogue closes
                if (a_event && a_event->menuName == RE::DialogueMenu::MENU_NAME) {
                    if (a_event->opening) askedFollower = {};
                    else if (askedFollower) OpenAskedFollower();
                }
                return RE::BSEventNotifyControl::kContinue;
            }

            RE::FormID lineID = 0;
        };
    }

    void TranslateEspText() {
        auto* data = RE::TESDataHandler::GetSingleton();
        if (!data) return;
        TranslateName(Power(), "$FSM_PowerName");
        TranslateName(data->LookupForm<RE::TESTopic>(dialogueTopicLocalID, pluginName), "$FSM_DialogueLine");
    }

    void RegisterCastWatcher() {
        if (auto* events = RE::ScriptEventSourceHolder::GetSingleton()) {
            events->AddEventSink<RE::TESSpellCastEvent>(PowerCastWatcher::GetSingleton());
        }
    }

    void RegisterHotkey() {
        CreateSettingsFileIfMissing();
        const auto iniPath = SettingsFilePath();
        const auto read = [&](const wchar_t* a_name) {
            const int unset = 0;
            return static_cast<std::uint32_t>(GetPrivateProfileIntW(L"Hotkey", a_name, unset, iniPath.c_str()));
        };
        hotkey = read(L"Key");
        hotkeyModifier = read(L"Modifier");
        logger::info("[FSM] hotkey {} modifier {}, 0 is off", hotkey.load(), hotkeyModifier.load());

        auto* input = RE::BSInputDeviceManager::GetSingleton();
        if (input) input->AddEventSink(HotkeyWatcher::GetSingleton());
    }

    Hotkey CurrentHotkey() { return {hotkey, hotkeyModifier}; }

    void ChangeHotkey(Hotkey a_hotkey) {
        hotkey = a_hotkey.key;
        hotkeyModifier = a_hotkey.modifier;

        const auto iniPath = SettingsFilePath();
        const auto save = [&](const wchar_t* a_name, std::uint32_t a_value) {
            return WritePrivateProfileStringW(L"Hotkey", a_name, std::to_wstring(a_value).c_str(), iniPath.c_str()) != 0;
        };
        const bool keySaved = save(L"Key", a_hotkey.key);
        const bool modifierSaved = save(L"Modifier", a_hotkey.modifier);
        logger::info("[FSM] hotkey changed to {} modifier {}", a_hotkey.key, a_hotkey.modifier);
        if (!keySaved || !modifierSaved) logger::warn("[FSM] could not save the hotkey to the INI");
    }

    void RegisterDialogueLine() {
        auto* data = RE::TESDataHandler::GetSingleton();
        auto* watcher = DialogueLineWatcher::GetSingleton();
        // The dialogue form may not be loaded yet, so only work out its ID
        watcher->lineID = data ? data->LookupFormID(dialogueLineLocalID, pluginName) : 0;
        if (watcher->lineID == 0) return;

        auto* ui = RE::UI::GetSingleton();
        auto* events = RE::ScriptEventSourceHolder::GetSingleton();
        if (!ui || !events) return;
        events->AddEventSink<RE::TESTopicInfoEvent>(watcher);
        ui->AddEventSink<RE::MenuOpenCloseEvent>(watcher);
    }

    void GivePowerToPlayer() {
        auto* power = Power();
        auto* player = RE::PlayerCharacter::GetSingleton();
        if (!power) {
            logger::warn("[FSM] {} not loaded: no Follower Skills power", pluginName);
            return;
        }
        if (player && !player->HasSpell(power)) {
            player->AddSpell(power);
            logger::info("[FSM] gave the player the Follower Skills power");
        }
    }
}
