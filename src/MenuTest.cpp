#include "../includes/PCH.h"

#include "../includes/FollowerProgress.h"
#include "../includes/MenuTest.h"

#include <Windows.h>
#include <intrin.h>
#include <span>

namespace FollowerSkillsMenu::MenuTest {

    namespace {

        class ViewedFollower {
        public:
            static void Show(RE::Actor* a_follower) { follower = a_follower; }
            static void Clear() { follower = nullptr; }
            static bool IsSet() { return follower != nullptr; }
            static RE::Actor* Get() { return follower; }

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

        // Pick build by version since IsAE is true on 1.7.104 too
        enum class GameBuild { kSE1597, kAE1170, kAE17104, kUnsupported };

        GameBuild CurrentBuild() {
            static const GameBuild build = [] {
                const auto version = REL::Module::get().version();
                if (version == REL::Version(1, 5, 97, 0)) return GameBuild::kSE1597;
                if (version == REL::Version(1, 6, 1170, 0)) return GameBuild::kAE1170;
                if (version == REL::Version(1, 7, 104, 0)) return GameBuild::kAE17104;
                return GameBuild::kUnsupported;
            }();
            return build;
        }

        template <class T>
        T ForBuild(T a_se, T a_ae, T a_17104) {
            switch (CurrentBuild()) {
                case GameBuild::kAE1170: return a_ae;
                case GameBuild::kAE17104: return a_17104;
                default: return a_se;
            }
        }

        // Custom Skills Framework draws the skill ring from its own DLL
        bool CalledFromStatsMenu(const void* a_returnAddress) {
            static const auto base = REL::Module::get().base();
            static const auto customSkills = ModuleRange::Of(L"CustomSkills.dll");
            static const std::uintptr_t menuBegin = base + ForBuild(0x8be900, 0x95f000, 0x976340);
            static const std::uintptr_t menuEnd = base + ForBuild(0x8cd000, 0x96d000, 0x984380);
            static const std::uintptr_t colorBegin = base + ForBuild(0x8dab00, 0x97b0b0, 0x992510);
            static const std::uintptr_t colorEnd = base + ForBuild(0x8dabc0, 0x97b180, 0x9925e0);
            const auto address = reinterpret_cast<std::uintptr_t>(a_returnAddress);
            const bool vanillaMenu = address >= menuBegin && address < menuEnd;
            const bool vanillaValueColor = address >= colorBegin && address < colorEnd;
            return vanillaMenu || vanillaValueColor || customSkills.Contains(address);
        }

        std::span<const std::uintptr_t> ForRuntime(std::span<const std::uintptr_t> a_se,
                                                   std::span<const std::uintptr_t> a_ae,
                                                   std::span<const std::uintptr_t> a_17104) {
            return ForBuild(a_se, a_ae, a_17104);
        }

        template <class Fn>
        void RedirectCalls(std::span<const std::uintptr_t> a_callSites, Fn* a_replacement, Fn*& a_original) {
            auto& trampoline = SKSE::GetTrampoline();
            for (const auto rva : a_callSites) {
                const auto site = REL::Module::get().base() + rva;
                const auto original = trampoline.write_call<5>(site, a_replacement);
                if (!a_original) a_original = reinterpret_cast<Fn*>(original);
            }
        }

        std::uintptr_t CallTarget(std::uintptr_t a_site) {
            const auto* bytes = reinterpret_cast<const std::uint8_t*>(a_site);
            if (bytes[0] != 0xE8) return 0;
            std::int32_t offset = 0;
            std::memcpy(&offset, bytes + 1, sizeof(offset));
            return a_site + 5 + offset;
        }

        bool CallReaches(std::uintptr_t a_target, const void* a_function) {
            const auto function = reinterpret_cast<std::uintptr_t>(a_function);
            if (a_target == function) return true;
            const auto* jump = reinterpret_cast<const std::uint8_t*>(a_target);
            const bool absoluteJump = jump[0] == 0xFF && jump[1] == 0x25 && jump[2] == 0 && jump[3] == 0 &&
                                      jump[4] == 0 && jump[5] == 0;
            if (!absoluteJump) return false;
            std::uintptr_t destination = 0;
            std::memcpy(&destination, jump + 6, sizeof(destination));
            return destination == function;
        }

        // A mod that hooks one of our sites after us (Experience.dll) replaces our redirect, so take it back and chain to it
        template <class Fn>
        void ReclaimCallSite(const char* a_name, std::uintptr_t a_rva, Fn* a_replacement, Fn*& a_original) {
            const auto site = REL::Module::get().base() + a_rva;
            const auto target = CallTarget(site);
            if (target == 0 || CallReaches(target, a_replacement)) return;
            a_original = reinterpret_cast<Fn*>(SKSE::GetTrampoline().write_call<5>(site, a_replacement));
            logger::info("[FSM] {} call site {:X} was taken by another mod, took it back and chained", a_name, a_rva);
        }

        namespace PerkStars {
            constexpr std::uintptr_t hasPerkCallsSE[] = {0x8c3407, 0x8cc8a4, 0x8cc919, 0x8cbd2e,
                                                         0x8cbde6, 0x8cbfb2, 0x8c80ef, 0x8c1a3f};
            constexpr std::uintptr_t hasPerkCallsAE[] = {0x96382f, 0x96c8a4, 0x96c919, 0x96bd7f,
                                                         0x96be36, 0x96c005, 0x96863f, 0x961e30};
            constexpr std::uintptr_t hasPerkCalls17104[] = {0x97ab6f, 0x983c24, 0x983c99, 0x9830ff,
                                                            0x9831b6, 0x983385, 0x97f99f, 0x979170};

            constexpr std::uintptr_t requirementCallsSE[] = {0x8cc8e3, 0x8cbd82, 0x8cbfed, 0x8cc03a,
                                                             0x8c8121, 0x8c1a75};
            constexpr std::uintptr_t requirementCallsAE[] = {0x96c8e3, 0x96bdd3, 0x96c040, 0x96c08d,
                                                             0x968671, 0x961e66};
            constexpr std::uintptr_t requirementCalls17104[] = {0x983c63, 0x983153, 0x9833c0, 0x98340d,
                                                                0x97f9d1, 0x9791a6};

            bool (*originalHasPerk)(RE::Actor*, RE::BGSPerk*) = nullptr;
            bool (*originalRequirements)(void*, RE::TESObjectREFR*, void*) = nullptr;

            bool HasPerk(RE::Actor* a_actor, RE::BGSPerk* a_perk) {
                return originalHasPerk(ViewedFollower::FollowerIfPlayer(a_actor), a_perk);
            }

            bool MeetsRequirements(void* a_conditions, RE::TESObjectREFR* a_subject, void* a_unknown) {
                return originalRequirements(a_conditions, ViewedFollower::FollowerIfPlayer(a_subject), a_unknown);
            }

            void Install() {
                RedirectCalls(ForRuntime(hasPerkCallsSE, hasPerkCallsAE, hasPerkCalls17104), HasPerk, originalHasPerk);
                RedirectCalls(ForRuntime(requirementCallsSE, requirementCallsAE, requirementCalls17104), MeetsRequirements, originalRequirements);
            }
        }

        namespace CharacterLevel {
            constexpr std::uintptr_t getLevelCallsSE[] = {0x8cc8c9, 0x8cbd68, 0x8c63a2};
            constexpr std::uintptr_t getLevelCallsAE[] = {0x96c8c9, 0x96bdb9, 0x966852};
            constexpr std::uintptr_t getLevelCalls17104[] = {0x983c49, 0x983139, 0x97dbb2};

            constexpr std::uintptr_t levelProgressCallsSE[] = {0x8c6396};
            constexpr std::uintptr_t levelProgressCallsAE[] = {0x966846};
            constexpr std::uintptr_t levelProgressCalls17104[] = {0x97dba6};

            constexpr std::uintptr_t levelUpReadyCallsSE[] = {0x8c0283};
            constexpr std::uintptr_t levelUpReadyCallsAE[] = {0x9606b7};
            constexpr std::uintptr_t levelUpReadyCalls17104[] = {0x9779f7};

            std::uint16_t (*originalGetLevel)(RE::Actor*) = nullptr;
            bool (*originalLevelUpReady)(void*) = nullptr;
            void (*originalLevelProgress)(void*, float*, float*) = nullptr;

            bool LevelUpReady(void* a_playerSkills) {
                if (ViewedFollower::IsSet()) return false;
                // The mod we chain to may call our old hook back, go to the game function then
                static thread_local bool inside = false;
                if (inside) {
                    static REL::Relocation<bool(void*)> gameLevelUpReady{REL::RelocationID(40558, 41565)};
                    return gameLevelUpReady(a_playerSkills);
                }
                inside = true;
                const bool ready = originalLevelUpReady(a_playerSkills);
                inside = false;
                return ready;
            }

            std::uint16_t GetLevel(RE::Actor* a_actor) {
                return originalGetLevel(ViewedFollower::FollowerIfPlayer(a_actor));
            }

            void LevelProgress(void* a_playerSkills, float* a_xp, float* a_threshold) {
                if (ViewedFollower::IsSet()) {
                    *a_xp = 0.0f;
                    *a_threshold = 1.0f;
                    return;
                }
                originalLevelProgress(a_playerSkills, a_xp, a_threshold);
            }

            void Install() {
                RedirectCalls(ForRuntime(getLevelCallsSE, getLevelCallsAE, getLevelCalls17104), GetLevel, originalGetLevel);
                RedirectCalls(ForRuntime(levelProgressCallsSE, levelProgressCallsAE, levelProgressCalls17104), LevelProgress, originalLevelProgress);
                RedirectCalls(ForRuntime(levelUpReadyCallsSE, levelUpReadyCallsAE, levelUpReadyCalls17104), LevelUpReady, originalLevelUpReady);
            }

            void Reclaim() {
                const auto site = ForRuntime(levelUpReadyCallsSE, levelUpReadyCallsAE, levelUpReadyCalls17104)[0];
                ReclaimCallSite("level-up ready", site, LevelUpReady, originalLevelUpReady);
            }
        }

        namespace ActorValues {
            constexpr std::uintptr_t skillRingCallsSE[] = {0x8c21c3};
            constexpr std::uintptr_t skillRingCallsAE[] = {0x962554};
            constexpr std::uintptr_t skillRingCalls17104[] = {0x979894};
            constexpr std::uintptr_t skillCardCallsSE[] = {0x8c2cc2};
            constexpr std::uintptr_t skillCardCallsAE[] = {0x9630cf};
            constexpr std::uintptr_t skillCardCalls17104[] = {0x97a40f};

            constexpr std::uintptr_t modifierCallsSE[] = {0x8c674e, 0x8c6a2a, 0x8c6cfc};
            constexpr std::uintptr_t modifierCallsAE[] = {0x966bee, 0x966ecb, 0x967193};
            constexpr std::uintptr_t modifierCalls17104[] = {0x97df4e, 0x97e22b, 0x97e4f3};

            constexpr std::uintptr_t valueColorCallsSE[] = {0x8c23b1, 0x8c6845, 0x8c6b17, 0x8c6de4};
            constexpr std::uintptr_t valueColorCallsAE[] = {0x962741, 0x966ce5, 0x966fb8, 0x96727b};
            constexpr std::uintptr_t valueColorCalls17104[] = {0x979a81, 0x97e045, 0x97e318, 0x97e5db};

            // Prevent followers from triggering Legendary reset at 100
            constexpr float legendaryThreshold = 100.0f;

            using SkillProgressFn = void(void*, RE::ActorValue, float*, float*, float*, std::uint32_t*);
            SkillProgressFn* originalSkillRing = nullptr;
            SkillProgressFn* originalSkillCard = nullptr;
            float (*originalModifier)(RE::Actor*, std::uint32_t, RE::ActorValue) = nullptr;
            const char* (*originalValueColor)(RE::ActorValue) = nullptr;
            REL::Relocation<float(RE::ActorValueOwner*, RE::ActorValue)> originalCurrentValue;
            REL::Relocation<float(RE::ActorValueOwner*, RE::ActorValue)> originalBaseValue;

            RE::ActorValueOwner* FollowerValues() { return ViewedFollower::Get()->AsActorValueOwner(); }

            // Custom Skills Framework uses made up AV ids that only the player path knows, an NPC read with one crashes
            bool IsCustomSkill(RE::ActorValue a_value) {
                return static_cast<std::uint32_t>(a_value) >= static_cast<std::uint32_t>(RE::ActorValue::kTotal);
            }

            float CurrentValue(RE::ActorValueOwner* a_owner, RE::ActorValue a_value) {
                if (ViewedFollower::IsSet() && !IsCustomSkill(a_value) && CalledFromStatsMenu(_ReturnAddress())) {
                    return FollowerValues()->GetActorValue(a_value);
                }
                return originalCurrentValue(a_owner, a_value);
            }

            float BaseValue(RE::ActorValueOwner* a_owner, RE::ActorValue a_value) {
                if (ViewedFollower::IsSet() && !IsCustomSkill(a_value) && CalledFromStatsMenu(_ReturnAddress())) {
                    const float base = FollowerValues()->GetBaseActorValue(a_value);
                    return (std::min)(base, legendaryThreshold - 1.0f);
                }
                return originalBaseValue(a_owner, a_value);
            }

            void FollowerSkillProgress(RE::ActorValue a_skill, float* a_level, float* a_xp, float* a_threshold,
                                       std::uint32_t* a_legendaryCount) {
                *a_level = FollowerValues()->GetBaseActorValue(a_skill);
                *a_xp = 0.0f;
                *a_threshold = 1.0f;
                *a_legendaryCount = 0;
            }

            void SkillRing(void* a_playerSkills, RE::ActorValue a_skill, float* a_level, float* a_xp,
                           float* a_threshold, std::uint32_t* a_legendaryCount) {
                if (ViewedFollower::IsSet() && !IsCustomSkill(a_skill)) {
                    FollowerSkillProgress(a_skill, a_level, a_xp, a_threshold, a_legendaryCount);
                    return;
                }
                static thread_local bool inside = false;
                if (inside) {
                    static REL::Relocation<SkillProgressFn> gameSkillProgress{REL::RelocationID(40552, 41559)};
                    gameSkillProgress(a_playerSkills, a_skill, a_level, a_xp, a_threshold, a_legendaryCount);
                    return;
                }
                inside = true;
                originalSkillRing(a_playerSkills, a_skill, a_level, a_xp, a_threshold, a_legendaryCount);
                inside = false;
            }

            void SkillCard(void* a_playerSkills, RE::ActorValue a_skill, float* a_level, float* a_xp,
                           float* a_threshold, std::uint32_t* a_legendaryCount) {
                if (ViewedFollower::IsSet() && !IsCustomSkill(a_skill)) {
                    FollowerSkillProgress(a_skill, a_level, a_xp, a_threshold, a_legendaryCount);
                    return;
                }
                originalSkillCard(a_playerSkills, a_skill, a_level, a_xp, a_threshold, a_legendaryCount);
            }

            float ModifierValue(RE::Actor* a_actor, std::uint32_t a_modifier, RE::ActorValue a_value) {
                if (IsCustomSkill(a_value)) return originalModifier(a_actor, a_modifier, a_value);
                return originalModifier(ViewedFollower::FollowerIfPlayer(a_actor), a_modifier, a_value);
            }

            const char* ValueColor(RE::ActorValue a_value) {
                auto* follower = ViewedFollower::Get();
                if (!follower || IsCustomSkill(a_value)) return originalValueColor(a_value);

                auto* values = follower->AsActorValueOwner();
                const float difference = values->GetActorValue(a_value) -
                                         (values->GetBaseActorValue(a_value) + ModifierValue(follower, 2, a_value));
                if (difference < 0.0f) return "#FF0000";
                if (difference > 0.0f) return "#189515";
                return "#FFFFFF";
            }

            void Install() {
                REL::Relocation<std::uintptr_t> playerValueOwner{RE::VTABLE_PlayerCharacter[5]};
                originalCurrentValue = playerValueOwner.write_vfunc(1, CurrentValue);
                originalBaseValue = playerValueOwner.write_vfunc(3, BaseValue);

                RedirectCalls(ForRuntime(skillRingCallsSE, skillRingCallsAE, skillRingCalls17104), SkillRing, originalSkillRing);
                RedirectCalls(ForRuntime(skillCardCallsSE, skillCardCallsAE, skillCardCalls17104), SkillCard, originalSkillCard);
                RedirectCalls(ForRuntime(modifierCallsSE, modifierCallsAE, modifierCalls17104), ModifierValue, originalModifier);
                RedirectCalls(ForRuntime(valueColorCallsSE, valueColorCallsAE, valueColorCalls17104), ValueColor, originalValueColor);
            }

            void Reclaim() {
                const auto site = ForRuntime(skillRingCallsSE, skillRingCallsAE, skillRingCalls17104)[0];
                ReclaimCallSite("skill XP ring", site, SkillRing, originalSkillRing);
            }
        }

        namespace Header {
            constexpr std::uintptr_t nameCallsSE[] = {0x8c62a4};
            constexpr std::uintptr_t nameCallsAE[] = {0x966754};
            constexpr std::uintptr_t nameCalls17104[] = {0x97dab4};

            constexpr std::uintptr_t actorBaseCallsSE[] = {0x8c655c};
            constexpr std::uintptr_t actorBaseCallsAE[] = {0x966a06};
            constexpr std::uintptr_t actorBaseCalls17104[] = {0x97dd66};

            const char* (*originalName)(RE::Actor*) = nullptr;
            RE::TESNPC* (*originalActorBase)(RE::Actor*) = nullptr;

            const char* Name(RE::Actor* a_actor) { return originalName(ViewedFollower::FollowerIfPlayer(a_actor)); }

            RE::TESNPC* ActorBase(RE::Actor* a_actor) {
                return originalActorBase(ViewedFollower::FollowerIfPlayer(a_actor));
            }

            void Install() {
                RedirectCalls(ForRuntime(nameCallsSE, nameCallsAE, nameCalls17104), Name, originalName);
                RedirectCalls(ForRuntime(actorBaseCallsSE, actorBaseCallsAE, actorBaseCalls17104), ActorBase, originalActorBase);
            }
        }

        namespace Buying {
            // StatsMenu::GetPerkPoints; hooked per call site since CSF patches the body
            constexpr std::uintptr_t perkPointCallsSE[] = {0x8c3456, 0x8c29f4, 0x8c2a9f, 0x8c852b, 0x8c1662,
                                                           0x8c1b5a, 0x8c1cb8, 0x8bfa4d, 0x8c0315};
            constexpr std::uintptr_t perkPointCallsAE[] = {0x963870, 0x962df4, 0x962e9f, 0x968aec, 0x961ad9,
                                                           0x961f3d, 0x96209b, 0x95fd91, 0x960749};
            constexpr std::uintptr_t perkPointCalls17104[] = {0x97abb0, 0x97a134, 0x97a1df, 0x97fe4c, 0x978e19,
                                                              0x97927d, 0x9793db, 0x9770d1, 0x977a89};

            // CommonLib's GetGameStatsData uses the SE offset, wrong on AE
            std::ptrdiff_t PlayerPerkPointsOffset() { return ForBuild<std::ptrdiff_t>(0xB01, 0xB09, 0xB11); }

            std::uint32_t (*originalPerkPoints)(void*) = nullptr;
            REL::Relocation<void(RE::Actor*, RE::BGSPerk*, std::uint32_t)> originalPlayerAddPerk;

            std::uint32_t PerkPoints(void* a_statsMenu) {
                if (auto* follower = ViewedFollower::Get()) return FollowerProgress::PerkPoints(follower);
                return originalPerkPoints(a_statsMenu);
            }

            std::uint8_t& PlayerPerkPoints() {
                auto* player = reinterpret_cast<std::byte*>(RE::PlayerCharacter::GetSingleton());
                return *reinterpret_cast<std::uint8_t*>(player + PlayerPerkPointsOffset());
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
                RedirectCalls(ForRuntime(perkPointCallsSE, perkPointCallsAE, perkPointCalls17104), PerkPoints, originalPerkPoints);
                REL::Relocation<std::uintptr_t> playerVtable{RE::VTABLE_PlayerCharacter[0]};
                originalPlayerAddPerk = playerVtable.write_vfunc(0xFB, PlayerAddPerk);
            }
        }

        struct CallSiteGroup {
            const char* name;
            std::span<const std::uintptr_t> sites;
            REL::RelocationID target;
        };

        std::vector<CallSiteGroup> CallSiteGroups() {
            return {
                {"HasPerk", ForRuntime(PerkStars::hasPerkCallsSE, PerkStars::hasPerkCallsAE, PerkStars::hasPerkCalls17104), REL::RelocationID(36690, 37698)},
                {"requirements", ForRuntime(PerkStars::requirementCallsSE, PerkStars::requirementCallsAE, PerkStars::requirementCalls17104), REL::RelocationID(29074, 29888)},
                {"GetLevel", ForRuntime(CharacterLevel::getLevelCallsSE, CharacterLevel::getLevelCallsAE, CharacterLevel::getLevelCalls17104), REL::RelocationID(36344, 37334)},
                {"level XP", ForRuntime(CharacterLevel::levelProgressCallsSE, CharacterLevel::levelProgressCallsAE, CharacterLevel::levelProgressCalls17104), REL::RelocationID(40553, 41560)},
                {"level-up ready", ForRuntime(CharacterLevel::levelUpReadyCallsSE, CharacterLevel::levelUpReadyCallsAE, CharacterLevel::levelUpReadyCalls17104), REL::RelocationID(40558, 41565)},
                {"skill XP ring", ForRuntime(ActorValues::skillRingCallsSE, ActorValues::skillRingCallsAE, ActorValues::skillRingCalls17104), REL::RelocationID(40552, 41559)},
                {"skill XP card", ForRuntime(ActorValues::skillCardCallsSE, ActorValues::skillCardCallsAE, ActorValues::skillCardCalls17104), REL::RelocationID(40552, 41559)},
                {"AV modifier", ForRuntime(ActorValues::modifierCallsSE, ActorValues::modifierCallsAE, ActorValues::modifierCalls17104), REL::RelocationID(37524, 38469)},
                {"value colour", ForRuntime(ActorValues::valueColorCallsSE, ActorValues::valueColorCallsAE, ActorValues::valueColorCalls17104), REL::RelocationID(52059, 52945)},
                {"name", ForRuntime(Header::nameCallsSE, Header::nameCallsAE, Header::nameCalls17104), REL::RelocationID(19355, 19782)},
                {"actor base", ForRuntime(Header::actorBaseCallsSE, Header::actorBaseCallsAE, Header::actorBaseCalls17104), REL::RelocationID(36675, 37683)},
                {"perk points", ForRuntime(Buying::perkPointCallsSE, Buying::perkPointCallsAE, Buying::perkPointCalls17104), REL::RelocationID(51664, 52537)},
            };
        }

        // Sites already hooked by another DLL pass and are chained
        bool CallSiteMatches(const CallSiteGroup& a_group, std::uintptr_t a_rva) {
            static const auto base = REL::Module::get().base();
            static const auto gameExe = ModuleRange::Of(nullptr);
            const auto target = CallTarget(base + a_rva);
            if (target == a_group.target.address()) return true;
            if (target == 0) {
                logger::error("[FSM] {} call site {:X} is not a call", a_group.name, a_rva);
                return false;
            }
            if (!gameExe.Contains(target)) {
                logger::info("[FSM] {} call site {:X} already hooked by another mod, chaining", a_group.name, a_rva);
                return true;
            }
            logger::error("[FSM] {} call site {:X} calls {:X}, expected {:X}", a_group.name, a_rva, target - base,
                          a_group.target.address() - base);
            return false;
        }

        bool AllCallSitesMatch() {
            bool allMatch = true;
            for (const auto& group : CallSiteGroups()) {
                std::size_t matched = 0;
                for (const auto rva : group.sites) {
                    if (CallSiteMatches(group, rva)) ++matched;
                }
                logger::info("[FSM] {}: {}/{} call sites ok", group.name, matched, group.sites.size());
                if (matched != group.sites.size()) allMatch = false;
            }
            return allMatch;
        }

        bool hooksInstalled = false;
        constexpr std::uint32_t openKey = 0x4C;  // NumPad5 DirectInput scan code

        RE::Actor* ConsoleSelectedActor() {
            auto selected = RE::Console::GetSelectedRef();
            auto* actor = selected ? selected->As<RE::Actor>() : nullptr;
            return actor && !actor->IsPlayerRef() ? actor : nullptr;
        }

        // The constellation art is see-through, the menu fades the world back in when it closes
        void FadeWorldToBlack() {
            using FadeFn = void(bool a_fadeOut, bool a_black, float a_seconds, bool a_stayFaded, float a_delay);
            static REL::Relocation<FadeFn> fadeGame{REL::RelocationID(51909, 52847)};
            fadeGame(true, true, 1.0f, true, 0.0f);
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
                static OpenKeyWatcher watcher;
                return &watcher;
            }

            RE::BSEventNotifyControl ProcessEvent(RE::InputEvent* const* a_events,
                                                  RE::BSTEventSource<RE::InputEvent*>*) override {
                auto* ui = RE::UI::GetSingleton();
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
            RE::SendHUDMessage::ShowHUDMessage("[FSM] Menu hooks not installed (needs 1.5.97, 1.6.1170 or 1.7.104)", nullptr, false);
            return;
        }
        auto* ui = RE::UI::GetSingleton();
        if (!a_follower || !ui || ui->IsMenuOpen(RE::StatsMenu::MENU_NAME)) return;

        CharacterLevel::Reclaim();
        ActorValues::Reclaim();

        FollowerProgress::CatchUpWithLevel(a_follower);
        ViewedFollower::Show(a_follower);
        logger::info("[FSM] opening StatsMenu for {} ({:08X}) level {}", a_follower->GetName(),
                     a_follower->GetFormID(), a_follower->GetLevel());
        if (auto* queue = RE::UIMessageQueue::GetSingleton()) {
            FadeWorldToBlack();
            queue->AddMessage(RE::StatsMenu::MENU_NAME, RE::UI_MESSAGE_TYPE::kShow, nullptr);
        }
    }

    void Install() {
        if (CurrentBuild() == GameBuild::kUnsupported) {
            logger::warn("[FSM] menu hooks skipped: call sites cover 1.5.97, 1.6.1170 and 1.7.104 only");
            return;
        }
        if (!AllCallSitesMatch()) {
            logger::error("[FSM] menu hooks skipped: call sites do not match this game build");
            return;
        }
        SKSE::AllocTrampoline(14 * 32);
        PerkStars::Install();
        CharacterLevel::Install();
        ActorValues::Install();
        Header::Install();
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
