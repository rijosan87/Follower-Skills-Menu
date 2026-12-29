#pragma once

#include <SKSE/Translation.h>

namespace FollowerSkillsMenu {

    inline std::string Translated(const std::string& a_key, std::string_view a_english) {
        std::string text;
        const bool found = SKSE::Translation::Translate(a_key, text) && !text.empty() && text != a_key;
        return found ? text : std::string{a_english};
    }
}
