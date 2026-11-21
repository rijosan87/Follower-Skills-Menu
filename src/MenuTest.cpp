#include "../includes/PCH.h"

#include "../includes/MenuTest.h"

#include <span>

namespace FollowerSkillsMenu::MenuTest {

    namespace {

        class ViewedFollower {
        public:
            static void Show(RE::Actor* a_follower) { follower = a_follower; } 		//  Remember the selected follower
            static void Clear() { follower = nullptr; }
            static bool IsSet() { return follower != nullptr; }
            static RE::Actor* Get() { return follower; }
			// Give the follower instead of player
            template <class T>
            static T* FollowerIfPlayer(T* a_asked) {
                if (follower && a_asked && a_asked == RE::PlayerCharacter::GetSingleton()) {
                    return follower;
                }
                return a_asked;
            }

        private:
            static inline RE::Actor* follower = nullptr;
        };

        template <class Fn>
        void RedirectCalls(std::span<const std::uintptr_t> a_callSites, Fn* a_replacement, Fn*& a_original) {
            auto& trampoline = SKSE::GetTrampoline();
            for (const auto rva : a_callSites) {
                const auto site = REL::Module::get().base() + rva;
                const auto original = trampoline.write_call<5>(site, a_replacement);
                if (!a_original) a_original = reinterpret_cast<Fn*>(original);
            }
        }

        namespace Header {
            // 0x1402ea5a0 (actor) -> display name of the actor's base.
            constexpr std::uintptr_t nameCalls[] = {0x966754};
            // 0x14068b1b0 (actor) -> base TESNPC; the menu reads the race name from it.
            constexpr std::uintptr_t actorBaseCalls[] = {0x966a06};

            const char* (*originalName)(RE::Actor*) = nullptr;
            RE::TESNPC* (*originalActorBase)(RE::Actor*) = nullptr;

            const char* Name(RE::Actor* a_actor) { return originalName(ViewedFollower::FollowerIfPlayer(a_actor)); }

            RE::TESNPC* ActorBase(RE::Actor* a_actor) {
                return originalActorBase(ViewedFollower::FollowerIfPlayer(a_actor));
            }

            void Install() {
                RedirectCalls(std::span{nameCalls}, Name, originalName);
                RedirectCalls(std::span{actorBaseCalls}, ActorBase, originalActorBase);
            }
        }
		
	// Hooks found by tracing the vanilla StatsMenu perk checks in Ghidra.
	// Each address is a call to one of the functions in 1.6.1170.

        namespace PerkStars {
            // Redirect the perk ownership checks to the viewed follower.
            // Covers perk descriptions, star states, line states, star text and rank selection.
            constexpr std::uintptr_t hasPerkCalls[] = {0x96382f, 0x96c8a4, 0x96c919, 0x96bd7f,
                                                       0x96be36, 0x96c005, 0x96863f, 0x961e30};
            // Do the same for perk requirement checks.
            constexpr std::uintptr_t requirementCalls[] = {0x96c8e3, 0x96bdd3, 0x96c040, 0x96c08d,
                                                           0x968671, 0x961e66};

            bool (*originalHasPerk)(RE::Actor*, RE::BGSPerk*) = nullptr;
            bool (*originalRequirements)(void*, RE::TESObjectREFR*, void*) = nullptr;

            bool HasPerk(RE::Actor* a_actor, RE::BGSPerk* a_perk) {
                 // Followers store their perks on the base NPC, not the actor instance.
                return originalHasPerk(ViewedFollower::FollowerIfPlayer(a_actor), a_perk);
            }

            bool MeetsRequirements(void* a_conditions, RE::TESObjectREFR* a_subject, void* a_unknown) {
                return originalRequirements(a_conditions, ViewedFollower::FollowerIfPlayer(a_subject), a_unknown);
            }

            void Install() {
                RedirectCalls(std::span{hasPerkCalls}, HasPerk, originalHasPerk);
                RedirectCalls(std::span{requirementCalls}, MeetsRequirements, originalRequirements);
            }
        }

        namespace CharacterLevel {
            // Actor::GetLevel 0x140666d00  for perk min and header levels
            constexpr std::uintptr_t getLevelCalls[] = {0x96c8c9, 0x96bdb9, 0x966852};
            // Level XP 0x14077ae10, fills the header bar.
            constexpr std::uintptr_t levelProgressCalls[] = {0x966846};
            // Level up ready check 0x14077b400 in StatsMenu::ProcessMessage
            constexpr std::uintptr_t levelUpReadyCalls[] = {0x9606b7};

            std::uint16_t (*originalGetLevel)(RE::Actor*) = nullptr;
            void (*originalLevelProgress)(void*, float*, float*) = nullptr;
            bool (*originalLevelUpReady)(void*) = nullptr;

            std::uint16_t GetLevel(RE::Actor* a_actor) {
                return originalGetLevel(ViewedFollower::FollowerIfPlayer(a_actor));
            }

            void LevelProgress(void* a_playerSkills, float* a_xp, float* a_threshold) {
                if (ViewedFollower::IsSet()) {
                    // Followers earn no level XP
                    *a_xp = 0.0f;
                    *a_threshold = 1.0f;
                    return;
                }
                originalLevelProgress(a_playerSkills, a_xp, a_threshold);
            }

            bool LevelUpReady(void* a_playerSkills) {
                // Keep the player pending level up for the player only.
                if (ViewedFollower::IsSet()) return false;
                return originalLevelUpReady(a_playerSkills);
            }

            void Install() {
                RedirectCalls(std::span{getLevelCalls}, GetLevel, originalGetLevel);
                RedirectCalls(std::span{levelProgressCalls}, LevelProgress, originalLevelProgress);
                RedirectCalls(std::span{levelUpReadyCalls}, LevelUpReady, originalLevelUpReady);
            }
        }

        bool hooksInstalled = false;
        constexpr std::uint32_t openKey = 0x4C;  // NumPad5 DirectInput scan code

        RE::Actor* ConsoleSelectedActor() {
            auto selected = RE::Console::GetSelectedRef();
            auto* actor = selected ? selected->As<RE::Actor>() : nullptr;
            return actor && !actor->IsPlayerRef() ? actor : nullptr;
        }

        void OpenForSelectedFollower() {
            auto* follower = ConsoleSelectedActor();
            if (!follower) {
                RE::SendHUDMessage::ShowHUDMessage("[FSM] Select a follower in the console first", nullptr, false);
                return;
            }
            OpenSkillsMenuFor(follower);
        }

        class StatsMenuClosedWatcher : public RE::BSTEventSink<RE::MenuOpenCloseEvent> {
        public:
            static StatsMenuClosedWatcher* GetSingleton() {
                static StatsMenuClosedWatcher watcher;
                return &watcher;
            }

            RE::BSEventNotifyControl ProcessEvent(const RE::MenuOpenCloseEvent* a_event,
                                                  RE::BSTEventSource<RE::MenuOpenCloseEvent>*) override {
                const bool statsMenuClosed =
                    a_event && !a_event->opening && a_event->menuName == RE::StatsMenu::MENU_NAME;
                if (statsMenuClosed && ViewedFollower::IsSet()) {
                    logger::info("[FSM] StatsMenu closed, back to the player");
                    ViewedFollower::Clear();
                }
                return RE::BSEventNotifyControl::kContinue;
            }
        };

        class OpenKeyWatcher : public RE::BSTEventSink<RE::InputEvent*> {
        public:
            static OpenKeyWatcher* GetSingleton() {
                static OpenKeyWatcher singleton;
                return &singleton;
            }

            RE::BSEventNotifyControl ProcessEvent(RE::InputEvent* const* a_events,
                                                  RE::BSTEventSource<RE::InputEvent*>*) override {
                auto* ui = RE::UI::GetSingleton();
                // Paused covers the console, where numpad digits are typed.
                if (!a_events || !ui || ui->GameIsPaused()) return RE::BSEventNotifyControl::kContinue;

                for (auto* event = *a_events; event; event = event->next) {
                    auto* button = event->AsButtonEvent();
                    const bool openKeyPressed = button && button->GetDevice() == RE::INPUT_DEVICE::kKeyboard &&
                                                button->IsDown() && button->GetIDCode() == openKey;
                    if (openKeyPressed) OpenForSelectedFollower();
                }
                return RE::BSEventNotifyControl::kContinue;
            }
        };
    }

    void OpenSkillsMenuFor(RE::Actor* a_follower) {
        if (!hooksInstalled) {
            RE::SendHUDMessage::ShowHUDMessage("[FSM] Menu hooks not installed (AE 1.6.1170 only)", nullptr, false);
            return;
        }
        auto* ui = RE::UI::GetSingleton();
        if (!a_follower || !ui || ui->IsMenuOpen(RE::StatsMenu::MENU_NAME)) return;

        ViewedFollower::Show(a_follower);
        logger::info("[FSM] opening StatsMenu for {} ({:08X}) level {}", a_follower->GetName(),
                     a_follower->GetFormID(), a_follower->GetLevel());
        if (auto* queue = RE::UIMessageQueue::GetSingleton()) {
            queue->AddMessage(RE::StatsMenu::MENU_NAME, RE::UI_MESSAGE_TYPE::kShow, nullptr);
        }
    }

    void Install() {
        if (REL::Module::get().version() != REL::Version(1, 6, 1170, 0)) {
            logger::warn("[FSM] menu hooks skipped: offsets are AE 1.6.1170 only");
            return;
        }
        SKSE::AllocTrampoline(14 * 32);
        Header::Install();
        PerkStars::Install();
        CharacterLevel::Install();
        hooksInstalled = true;
        logger::info("[FSM] menu hooks installed");
    }

    void RegisterInput() {
        if (auto* input = RE::BSInputDeviceManager::GetSingleton()) {
            input->AddEventSink(OpenKeyWatcher::GetSingleton());
        }
        if (auto* ui = RE::UI::GetSingleton()) {
            ui->AddEventSink(StatsMenuClosedWatcher::GetSingleton());
        }
    }
}
