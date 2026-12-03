#pragma once

namespace FollowerSkillsMenu::FollowerProgress {

    void CatchUpWithLevel(RE::Actor* a_follower);
    std::uint32_t PerkPoints(RE::Actor* a_follower);
    bool BuyPerk(RE::Actor* a_follower, RE::BGSPerk* a_perk);
    void RegisterSerialization();
}
