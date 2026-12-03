#include "../includes/PCH.h"

#include "../includes/FollowerProgress.h"

#include <map>
#include <set>
#include <utility>

namespace FollowerSkillsMenu::FollowerProgress {

    namespace {

        struct Follower {
            std::uint32_t perkPoints = 0;
            std::uint16_t lastSeenLevel = 0;
            std::vector<RE::FormID> boughtPerks;
        };

        std::mutex lock;
        std::map<RE::FormID, Follower> followers;

        // Refresh cached armor rating and carry weight after base perk edits
        void RefreshDerivedValues(RE::Actor* a_actor) {
            a_actor->OnArmorActorValueChanged();
            if (auto* inventory = a_actor->GetInventoryChanges()) {
                inventory->armorWeight = inventory->totalWeight;
                inventory->totalWeight = -1.0f;
                a_actor->GetActorRuntimeData().equippedWeight = -1.0f;
            }
        }

        bool GivePerk(RE::Actor* a_actor, RE::BGSPerk* a_perk) {
            auto* npc = a_actor->GetActorBase();
            if (!npc || !npc->AddPerk(a_perk, 1)) return false;
            for (auto* entry : a_perk->perkEntries) {
                if (entry) entry->ApplyPerkEntry(a_actor);
            }
            RefreshDerivedValues(a_actor);
            return true;
        }

        bool TakePerk(RE::Actor* a_actor, RE::BGSPerk* a_perk) {
            auto* npc = a_actor->GetActorBase();
            if (!npc || !npc->RemovePerk(a_perk)) return false;
            for (auto* entry : a_perk->perkEntries) {
                if (entry) entry->RemovePerkEntry(a_actor);
            }
            RefreshDerivedValues(a_actor);
            return true;
        }

        std::uint32_t CountSkillTreePerks(RE::TESNPC* a_npc) {
            std::uint32_t owned = 0;
            std::set<RE::BGSPerk*> counted;
            for (auto skill = RE::ActorValue::kOneHanded; skill <= RE::ActorValue::kEnchanting;
                 skill = static_cast<RE::ActorValue>(std::to_underlying(skill) + 1)) {
                auto* info = RE::ActorValueList::GetActorValueInfo(skill);
                auto* root = info ? info->perkTree : nullptr;
                if (!root) continue;

                std::vector<RE::BGSSkillPerkTreeNode*> pending{root};
                std::set<RE::BGSSkillPerkTreeNode*> visited;
                while (!pending.empty()) {
                    auto* node = pending.back();
                    pending.pop_back();
                    if (!node || !visited.insert(node).second) continue;
                    for (auto* rank = node->perk; rank; rank = rank->nextPerk) {
                        if (counted.insert(rank).second && a_npc->GetPerkIndex(rank).has_value()) ++owned;
                    }
                    for (auto* child : node->children) pending.push_back(child);
                }
            }
            return owned;
        }

        constexpr std::uint32_t recordType = 'FSFP';
        constexpr std::uint32_t recordVersion = 1;
        constexpr std::uint32_t proofTestRecordType = 'FSPT';
        constexpr std::uint32_t maxFollowers = 1'000;
        constexpr std::uint32_t maxPerksPerFollower = 2'000;

        void OnSave(SKSE::SerializationInterface* a_save) {
            std::scoped_lock guard(lock);
            if (!a_save->OpenRecord(recordType, recordVersion)) {
                logger::error("[FSM] save: OpenRecord failed");
                return;
            }
            bool ok = a_save->WriteRecordData(static_cast<std::uint32_t>(followers.size()));
            for (const auto& [actorID, follower] : followers) {
                ok = ok && a_save->WriteRecordData(actorID) && a_save->WriteRecordData(follower.perkPoints) &&
                     a_save->WriteRecordData(follower.lastSeenLevel) &&
                     a_save->WriteRecordData(static_cast<std::uint32_t>(follower.boughtPerks.size()));
                for (const auto perkID : follower.boughtPerks) ok = ok && a_save->WriteRecordData(perkID);
            }
            if (!ok) logger::error("[FSM] save: write failed");
            else logger::info("[FSM] save: {} followers", followers.size());
        }

        RE::FormID ReadFormID(SKSE::SerializationInterface* a_load) {
            RE::FormID saved = 0, resolved = 0;
            if (a_load->ReadRecordData(saved) != sizeof(saved)) return 0;
            if (!a_load->ResolveFormID(saved, resolved)) return 0;
            return resolved;
        }

        void ReadCurrentRecord(SKSE::SerializationInterface* a_load, std::uint32_t a_length,
                               std::map<RE::FormID, Follower>& a_out) {
            std::uint32_t count = 0;
            if (a_load->ReadRecordData(count) != sizeof(count) || count > maxFollowers || count > a_length / 14) {
                logger::error("[FSM] load: bad follower count {} for length {}", count, a_length);
                return;
            }
            for (std::uint32_t i = 0; i < count; ++i) {
                const RE::FormID actorID = ReadFormID(a_load);
                Follower follower;
                std::uint32_t perkCount = 0;
                if (a_load->ReadRecordData(follower.perkPoints) != sizeof(follower.perkPoints) ||
                    a_load->ReadRecordData(follower.lastSeenLevel) != sizeof(follower.lastSeenLevel) ||
                    a_load->ReadRecordData(perkCount) != sizeof(perkCount) || perkCount > maxPerksPerFollower) {
                    logger::error("[FSM] load: truncated at follower {}", i);
                    return;
                }
                for (std::uint32_t p = 0; p < perkCount; ++p) {
                    if (const auto perkID = ReadFormID(a_load)) follower.boughtPerks.push_back(perkID);
                }
                if (actorID) a_out[actorID] = std::move(follower);
                else logger::warn("[FSM] load: dropped a follower whose plugin is missing");
            }
        }

        void ReadProofTestRecord(SKSE::SerializationInterface* a_load, std::uint32_t a_length,
                                 std::map<RE::FormID, Follower>& a_out) {
            std::uint32_t count = 0;
            if (a_load->ReadRecordData(count) != sizeof(count) || count > maxFollowers || count > a_length / 8) {
                logger::error("[FSM] load: bad proof test count {}", count);
                return;
            }
            for (std::uint32_t i = 0; i < count; ++i) {
                const auto actorID = ReadFormID(a_load);
                const auto perkID = ReadFormID(a_load);
                if (actorID && perkID) a_out[actorID].boughtPerks.push_back(perkID);
            }
        }

        void OnLoad(SKSE::SerializationInterface* a_load) {
            std::map<RE::FormID, Follower> loaded;
            std::uint32_t type = 0, version = 0, length = 0;
            while (a_load->GetNextRecordInfo(type, version, length)) {
                // Skip unread bytes on a bad record so later ones still load
                if (type == recordType && version == recordVersion) ReadCurrentRecord(a_load, length, loaded);
                else if (type == proofTestRecordType && version == 1) ReadProofTestRecord(a_load, length, loaded);
                else logger::warn("[FSM] load: skipped record {:08X} v{}", type, version);
            }

            for (auto& [actorID, follower] : loaded) {
                auto* actor = RE::TESForm::LookupByID<RE::Actor>(actorID);
                if (!actor) continue;
                for (const auto perkID : follower.boughtPerks) {
                    if (auto* perk = RE::TESForm::LookupByID<RE::BGSPerk>(perkID)) GivePerk(actor, perk);
                }
                logger::info("[FSM] load: {} has {} bought perks, {} points, last level {}", actor->GetName(),
                             follower.boughtPerks.size(), follower.perkPoints, follower.lastSeenLevel);
            }

            std::scoped_lock guard(lock);
            followers = std::move(loaded);
        }

        void OnRevert(SKSE::SerializationInterface*) {
            std::scoped_lock guard(lock);
            for (const auto& [actorID, follower] : followers) {
                auto* actor = RE::TESForm::LookupByID<RE::Actor>(actorID);
                if (!actor) continue;
                for (const auto perkID : follower.boughtPerks) {
                    if (auto* perk = RE::TESForm::LookupByID<RE::BGSPerk>(perkID)) TakePerk(actor, perk);
                }
            }
            followers.clear();
        }
    }

    void CatchUpWithLevel(RE::Actor* a_follower) {
        auto* npc = a_follower->GetActorBase();
        if (!npc) return;
        const std::uint16_t level = a_follower->GetLevel();

        std::scoped_lock guard(lock);
        auto& follower = followers[a_follower->GetFormID()];
        if (follower.lastSeenLevel == 0) {
            const std::int64_t pool =
                static_cast<std::int64_t>(level) - 1 - static_cast<std::int64_t>(CountSkillTreePerks(npc));
            follower.perkPoints = static_cast<std::uint32_t>((std::max)(pool, std::int64_t{0}));
            follower.lastSeenLevel = level;
            logger::info("[FSM] {} first open: level {}, starting pool {}", a_follower->GetName(), level,
                         follower.perkPoints);
        } else if (level > follower.lastSeenLevel) {
            follower.perkPoints += level - follower.lastSeenLevel;
            logger::info("[FSM] {} levelled {} -> {}, points now {}", a_follower->GetName(),
                         follower.lastSeenLevel, level, follower.perkPoints);
            follower.lastSeenLevel = level;
        }
    }

    std::uint32_t PerkPoints(RE::Actor* a_follower) {
        std::scoped_lock guard(lock);
        const auto found = followers.find(a_follower->GetFormID());
        return found != followers.end() ? found->second.perkPoints : 0;
    }

    bool BuyPerk(RE::Actor* a_follower, RE::BGSPerk* a_perk) {
        std::scoped_lock guard(lock);
        auto& follower = followers[a_follower->GetFormID()];
        if (follower.perkPoints == 0) return false;
        if (!GivePerk(a_follower, a_perk)) return false;

        --follower.perkPoints;
        follower.boughtPerks.push_back(a_perk->GetFormID());
        logger::info("[FSM] {} bought '{}' ({:08X}), points left {}", a_follower->GetName(), a_perk->GetName(),
                     a_perk->GetFormID(), follower.perkPoints);
        return true;
    }

    void RegisterSerialization() {
        auto* serialization = SKSE::GetSerializationInterface();
        serialization->SetUniqueID('FSKM');
        serialization->SetSaveCallback(OnSave);
        serialization->SetLoadCallback(OnLoad);
        serialization->SetRevertCallback(OnRevert);
        logger::info("[FSM] follower progress co-save registered");
    }
}
