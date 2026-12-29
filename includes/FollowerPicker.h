#pragma once

namespace FollowerSkillsMenu::FollowerPicker {
    void TranslateEspText();
    void RegisterCastWatcher();
    void GivePowerToPlayer();
    void RegisterHotkey();

    // Key 0 is off. Modifier 0 none, 1 Alt, 2 Ctrl, 3 Shift
    struct Hotkey {
        std::uint32_t key;
        std::uint32_t modifier;
    };
    Hotkey CurrentHotkey();
    void ChangeHotkey(Hotkey a_hotkey);

    void RegisterDialogueLine();
}
