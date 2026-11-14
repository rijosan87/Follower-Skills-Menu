#include "../includes/PCH.h"

#include "../includes/MenuTest.h"

namespace FollowerSkillsMenu::MenuTest {

    namespace {

        constexpr std::uint32_t openKey = 0x4C;  // NumPad5 DirectInput scan code

        class OpenKeyWatcher : public RE::BSTEventSink<RE::InputEvent*> {
        public:
            static OpenKeyWatcher* GetSingleton() {
                static OpenKeyWatcher singleton;
                return &singleton;
            }

            RE::BSEventNotifyControl ProcessEvent(RE::InputEvent* const* a_events,
                                                  RE::BSTEventSource<RE::InputEvent*>*) override {
                for (auto* event = a_events ? *a_events : nullptr; event; event = event->next) {
                    auto* button = event->AsButtonEvent();
                    const bool openKeyPressed = button && button->GetDevice() == RE::INPUT_DEVICE::kKeyboard &&
                                                button->IsDown() && button->GetIDCode() == openKey;
                    if (openKeyPressed) logger::info("NumPad5 pressed");
                }
                return RE::BSEventNotifyControl::kContinue;
            }
        };
    }

    void RegisterInput() {
        if (auto* input = RE::BSInputDeviceManager::GetSingleton()) {
            input->AddEventSink(OpenKeyWatcher::GetSingleton());
        }
    }
}
