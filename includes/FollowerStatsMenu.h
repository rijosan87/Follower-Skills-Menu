#pragma once

namespace FollowerSkillsMenu::FollowerStatsMenu {
    void Install();
    void RegisterCloseWatcher();
    void OpenSkillsMenuFor(RE::Actor* a_follower);
}
