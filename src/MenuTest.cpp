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
