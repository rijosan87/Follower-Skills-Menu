#include "../includes/PCH.h"

#include "../includes/FollowerPicker.h"
#include "../includes/FollowerStatsMenu.h"

namespace FollowerSkillsMenu::FollowerPicker {

    namespace {

        constexpr std::string_view pluginName = "FollowerSkillsMenu.esp";
        constexpr RE::FormID powerLocalID = 0x800;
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
                RE::SendHUDMessage::ShowHUDMessage("No followers nearby", nullptr, false);
                return;
            }

            RE::BSString question{"Whose skills?"};
            RE::BSTArray<RE::BSString> buttons;
            for (const auto& handle : followers) {
                auto actor = handle.get();
                buttons.push_back(RE::BSString{actor ? actor->GetName() : "?"});
            }
            buttons.push_back(RE::BSString{"Cancel"});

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
    }

    void RegisterCastWatcher() {
        if (auto* events = RE::ScriptEventSourceHolder::GetSingleton()) {
            events->AddEventSink<RE::TESSpellCastEvent>(PowerCastWatcher::GetSingleton());
        }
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
