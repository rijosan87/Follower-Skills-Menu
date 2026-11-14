#include "../includes/PCH.h"

#include "../includes/MenuTest.h"

namespace FollowerSkillsMenu::MenuTest {

    namespace {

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
            OpenFor(follower);
        }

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

    void OpenFor(RE::Actor* a_follower) {
        auto* ui = RE::UI::GetSingleton();
        if (!a_follower || !ui || ui->IsMenuOpen(RE::StatsMenu::MENU_NAME)) return;

        logger::info("[FSM] opening StatsMenu for {} ({:08X}) level {}", a_follower->GetName(),
                     a_follower->GetFormID(), a_follower->GetLevel());
        if (auto* queue = RE::UIMessageQueue::GetSingleton()) {
            queue->AddMessage(RE::StatsMenu::MENU_NAME, RE::UI_MESSAGE_TYPE::kShow, nullptr);
        }
    }

    void RegisterInput() {
        if (auto* input = RE::BSInputDeviceManager::GetSingleton()) {
            input->AddEventSink(OpenKeyWatcher::GetSingleton());
        }
    }
}
