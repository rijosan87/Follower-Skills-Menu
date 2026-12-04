#include "../includes/PCH.h"

#include "../includes/MenuTest.h"
#include "../includes/FollowerProgress.h"

#include <Windows.h>
#include <intrin.h>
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

        // Empty when the DLL isn't loaded
        struct ModuleRange {
            std::uintptr_t begin = 0;
            std::uintptr_t end = 0;

            static ModuleRange Of(const wchar_t* a_dllName) {
                ModuleRange range;
                if (const auto module = GetModuleHandleW(a_dllName)) {
                    const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(module);
                    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS*>(
                        reinterpret_cast<const std::byte*>(module) + dos->e_lfanew);
                    range.begin = reinterpret_cast<std::uintptr_t>(module);
                    range.end = range.begin + nt->OptionalHeader.SizeOfImage;
                }
                return range;
            }

            bool Contains(std::uintptr_t a_address) const { return a_address >= begin && a_address < end; }
        };

        // Only redirect Skills menu calls
		// Custom Skills Framework draws the skill ring from its own DLL
        bool CalledFromStatsMenu(const void* a_returnAddress) {
            static const auto base = REL::Module::get().base();
            static const auto customSkills = ModuleRange::Of(L"CustomSkills.dll");
            // StatsMenu code.
            static const std::uintptr_t menuBegin = base + 0x95f000;
            static const std::uintptr_t menuEnd = base + 0x96d000;
            // Value colour helper, Custom Skills Framework calls this
            static const std::uintptr_t colorBegin = base + 0x97b0b0;
            static const std::uintptr_t colorEnd = base + 0x97b180;
            const auto address = reinterpret_cast<std::uintptr_t>(a_returnAddress);
            const bool vanillaMenu = address >= menuBegin && address < menuEnd;
            const bool vanillaValueColor = address >= colorBegin && address < colorEnd;
            return vanillaMenu || vanillaValueColor || customSkills.Contains(address);
        }

        namespace ActorValues {
            // Skill XP, progress arc and description card
            constexpr std::uintptr_t skillProgressCalls[] = {0x962554, 0x9630cf};
            // Health, Magicka and Stamina modifier calls
            constexpr std::uintptr_t modifierCalls[] = {0x966bee, 0x966ecb, 0x967193};
            // Value colour calls (green, red or white)
            constexpr std::uintptr_t valueColorCalls[] = {0x962741, 0x966ce5, 0x966fb8, 0x96727b};

            // Prevent followers from triggering Legendary reset at 100
            constexpr float legendaryThreshold = 100.0f;

            void (*originalSkillProgress)(void*, RE::ActorValue, float*, float*, float*, std::uint32_t*) = nullptr;
            float (*originalModifier)(RE::Actor*, std::uint32_t, RE::ActorValue) = nullptr;
            const char* (*originalValueColor)(RE::ActorValue) = nullptr;
            REL::Relocation<float(RE::ActorValueOwner*, RE::ActorValue)> originalCurrentValue;
            REL::Relocation<float(RE::ActorValueOwner*, RE::ActorValue)> originalBaseValue;

            RE::ActorValueOwner* FollowerValues() { return ViewedFollower::Get()->AsActorValueOwner(); }

            float CurrentValue(RE::ActorValueOwner* a_owner, RE::ActorValue a_value) {
                if (ViewedFollower::IsSet() && CalledFromStatsMenu(_ReturnAddress())) {
                    return FollowerValues()->GetActorValue(a_value);
                }
                return originalCurrentValue(a_owner, a_value);
            }

            float BaseValue(RE::ActorValueOwner* a_owner, RE::ActorValue a_value) {
                if (ViewedFollower::IsSet() && CalledFromStatsMenu(_ReturnAddress())) {
                    const float base = FollowerValues()->GetBaseActorValue(a_value);
                    return (std::min)(base, legendaryThreshold - 1.0f);
                }
                return originalBaseValue(a_owner, a_value);
            }

            void SkillProgress(void* a_playerSkills, RE::ActorValue a_skill, float* a_level, float* a_xp,
                               float* a_threshold, std::uint32_t* a_legendaryCount) {
                if (ViewedFollower::IsSet()) {
                    // Get the followers actor values
                    *a_level = FollowerValues()->GetBaseActorValue(a_skill);
                    *a_xp = 0.0f;
                    *a_threshold = 1.0f;
                    *a_legendaryCount = 0;
                    return;
                }
                originalSkillProgress(a_playerSkills, a_skill, a_level, a_xp, a_threshold, a_legendaryCount);
            }

            float ModifierValue(RE::Actor* a_actor, std::uint32_t a_modifier, RE::ActorValue a_value) {
                return originalModifier(ViewedFollower::FollowerIfPlayer(a_actor), a_modifier, a_value);
            }

            const char* ValueColor(RE::ActorValue a_value) {
                auto* follower = ViewedFollower::Get();
                if (!follower) return originalValueColor(a_value);

                // Return the followers values called from the Skills menu
                auto* values = follower->AsActorValueOwner();
                const float difference = values->GetActorValue(a_value) -
                                         (values->GetBaseActorValue(a_value) + ModifierValue(follower, 2, a_value));
                if (difference < 0.0f) return "#FF0000";
                if (difference > 0.0f) return "#189515";
                return "#FFFFFF";
            }

            void Install() {
                // The menu reads through the player ActorValueOwner vtable.
                REL::Relocation<std::uintptr_t> playerValueOwner{RE::VTABLE_PlayerCharacter[5]};
                originalCurrentValue = playerValueOwner.write_vfunc(1, CurrentValue);
                originalBaseValue = playerValueOwner.write_vfunc(3, BaseValue);

                RedirectCalls(std::span{skillProgressCalls}, SkillProgress, originalSkillProgress);
                RedirectCalls(std::span{modifierCalls}, ModifierValue, originalModifier);
                RedirectCalls(std::span{valueColorCalls}, ValueColor, originalValueColor);
            }
        }

        namespace Buying {
            // StatsMenu::GetPerkPoints 0x1409673b0; hooked per call site since CSF patches the body
            constexpr std::uintptr_t perkPointCalls[] = {0x963870, 0x962df4, 0x962e9f, 0x968aec, 0x961ad9,
                                                         0x961f3d, 0x96209b, 0x95fd91, 0x960749};
            // CommonLib's GetGameStatsData uses the SE offset, wrong on AE
            constexpr std::ptrdiff_t playerPerkPointsOffset = 0xB09;

            std::uint32_t (*originalPerkPoints)(void*) = nullptr;
            REL::Relocation<void(RE::Actor*, RE::BGSPerk*, std::uint32_t)> originalPlayerAddPerk;

            std::uint32_t PerkPoints(void* a_statsMenu) {
                if (auto* follower = ViewedFollower::Get()) return FollowerProgress::PerkPoints(follower);
                return originalPerkPoints(a_statsMenu);
            }

            std::uint8_t& PlayerPerkPoints() {
                auto* player = reinterpret_cast<std::byte*>(RE::PlayerCharacter::GetSingleton());
                return *reinterpret_cast<std::uint8_t*>(player + playerPerkPointsOffset);
            }

            // Give the perk to the follower and bump player points by 1 so the menu's -1 nets to 0
            void PlayerAddPerk(RE::Actor* a_player, RE::BGSPerk* a_perk, std::uint32_t a_rank) {
                auto* follower = ViewedFollower::Get();
                if (follower && a_perk && CalledFromStatsMenu(_ReturnAddress())) {
                    if (!FollowerProgress::BuyPerk(follower, a_perk)) {
                        logger::warn("[FSM] could not buy '{}' for {}", a_perk->GetName(), follower->GetName());
                    }
                    if (auto& playerPoints = PlayerPerkPoints(); playerPoints < 255) ++playerPoints;
                    return;
                }
                originalPlayerAddPerk(a_player, a_perk, a_rank);
            }

            void Install() {
                RedirectCalls(std::span{perkPointCalls}, PerkPoints, originalPerkPoints);
                REL::Relocation<std::uintptr_t> playerVtable{RE::VTABLE_PlayerCharacter[0]};
                originalPlayerAddPerk = playerVtable.write_vfunc(0xFB, PlayerAddPerk);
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

        FollowerProgress::CatchUpWithLevel(a_follower);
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
        ActorValues::Install();
        Buying::Install();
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
