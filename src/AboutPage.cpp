#include "../includes/PCH.h"

#include "../includes/AboutPage.h"
#include "../includes/FollowerPicker.h"
#include "../includes/KeyNames.h"
#include "../includes/Translation.h"
#include "../includes/VersionNotice.h"

#pragma warning(push)
#pragma warning(disable : 4099 5054)
#include "../includes/SKSEMenuFramework.h"
#pragma warning(pop)

namespace FollowerSkillsMenu::AboutPage {

    namespace {

        struct Note {
            const char* title;
            const char* text;
        };

        // English on purpose, the notes change every version
        constexpr Note whatsNew[] = {
            {"Dialogue", "Ask a follower \"Let me see your skills.\" to open their skills directly."},
            {"Hotkey", "Open the follower list with a key. Set it on the settings page or in FollowerSkillsMenu.ini, it is off by default."},
            {"Translation", "The mod's text can now be translated."},
        };

        constexpr ImGuiMCP::ImVec4 headingColor{0.88f, 0.84f, 0.72f, 1.0f};
        constexpr ImGuiMCP::ImVec4 titleColor{0.96f, 0.84f, 0.56f, 1.0f};

        void DrawKeyPicker(FollowerPicker::Hotkey& a_hotkey, const char* a_label, const char* a_notSet) {
            const auto* listed = std::ranges::find(keyNames, a_hotkey.key, &KeyName::code);
            std::string current = std::format("Key {}", a_hotkey.key);
            if (a_hotkey.key == 0) current = a_notSet;
            else if (listed != std::end(keyNames)) current = listed->name;

            if (!ImGuiMCP::BeginCombo(a_label, current.c_str())) return;
            if (ImGuiMCP::Selectable(a_notSet, a_hotkey.key == 0)) a_hotkey.key = 0;
            for (const auto& entry : keyNames) {
                if (ImGuiMCP::Selectable(entry.name, a_hotkey.key == entry.code)) a_hotkey.key = entry.code;
            }
            ImGuiMCP::EndCombo();
        }

        void DrawModifierPicker(FollowerPicker::Hotkey& a_hotkey, const char* a_label, const char* a_notSet) {
            const char* names[] = {a_notSet, "Alt", "Ctrl", "Shift"};
            const auto current = a_hotkey.modifier < std::size(names) ? a_hotkey.modifier : 0;
            if (!ImGuiMCP::BeginCombo(a_label, names[current])) return;
            for (std::uint32_t i = 0; i < std::size(names); ++i) {
                if (ImGuiMCP::Selectable(names[i], current == i)) a_hotkey.modifier = i;
            }
            ImGuiMCP::EndCombo();
        }

        void __stdcall RenderSettings() {
            static const std::string title = Translated("$FSM_HotkeyTitle", "Follower list hotkey");
            static const std::string key = Translated("$FSM_Key", "Key");
            static const std::string modifier = Translated("$FSM_Modifier", "Hold with it");
            static const std::string notSet = Translated("$FSM_NotSet", "None");

            const auto before = FollowerPicker::CurrentHotkey();
            auto chosen = before;
            ImGuiMCP::TextColored(headingColor, "%s", title.c_str());
            ImGuiMCP::Separator();
            DrawKeyPicker(chosen, key.c_str(), notSet.c_str());
            DrawModifierPicker(chosen, modifier.c_str(), notSet.c_str());
            if (chosen.key != before.key || chosen.modifier != before.modifier) FollowerPicker::ChangeHotkey(chosen);
        }

        void __stdcall RenderAbout() {
            static const std::string version = VersionNotice::CurrentVersion();
            static const std::string heading = Translated("$FSM_WhatsNew", "What's New");

            ImGuiMCP::Text("Follower Skills Menu v%s", version.c_str());
            ImGuiMCP::Spacing();
            ImGuiMCP::TextColored(headingColor, "%s", heading.c_str());
            ImGuiMCP::Separator();
            for (const auto& note : whatsNew) {
                ImGuiMCP::TextColored(titleColor, "%s", note.title);
                ImGuiMCP::Indent();
                ImGuiMCP::TextWrapped("%s", note.text);
                ImGuiMCP::Unindent();
            }
        }
    }

    void Register() {
        const auto framework = GetMenuFrameworkModule();
        if (!framework || !GetProcAddress(framework, "AddSectionItem")) return;

        SKSEMenuFramework::SetSection("Follower Skills Menu");
        SKSEMenuFramework::AddSectionItem(Translated("$FSM_Settings", "Settings"), &RenderSettings);
        SKSEMenuFramework::AddSectionItem(Translated("$FSM_About", "About"), &RenderAbout);
        logger::info("[FSM] pages added to SKSE Menu Framework");
    }
}
