#pragma once

#include <cstdint>

namespace FollowerSkillsMenu {

    struct KeyName {
        std::uint32_t code;
        const char* name;
    };

    inline constexpr KeyName keyNames[] = {
        {0x3B, "F1"}, {0x3C, "F2"}, {0x3D, "F3"}, {0x3E, "F4"}, {0x3F, "F5"}, {0x40, "F6"},
        {0x41, "F7"}, {0x42, "F8"}, {0x43, "F9"}, {0x44, "F10"}, {0x57, "F11"}, {0x58, "F12"},
        {0x1E, "A"}, {0x30, "B"}, {0x2E, "C"}, {0x20, "D"}, {0x12, "E"}, {0x21, "F"}, {0x22, "G"},
        {0x23, "H"}, {0x17, "I"}, {0x24, "J"}, {0x25, "K"}, {0x26, "L"}, {0x32, "M"}, {0x31, "N"},
        {0x18, "O"}, {0x19, "P"}, {0x10, "Q"}, {0x13, "R"}, {0x1F, "S"}, {0x14, "T"}, {0x16, "U"},
        {0x2F, "V"}, {0x11, "W"}, {0x2D, "X"}, {0x15, "Y"}, {0x2C, "Z"},
        {0x02, "1"}, {0x03, "2"}, {0x04, "3"}, {0x05, "4"}, {0x06, "5"}, {0x07, "6"}, {0x08, "7"},
        {0x09, "8"}, {0x0A, "9"}, {0x0B, "0"},
        {0x52, "Num0"}, {0x4F, "Num1"}, {0x50, "Num2"}, {0x51, "Num3"}, {0x4B, "Num4"}, {0x4C, "Num5"},
        {0x4D, "Num6"}, {0x47, "Num7"}, {0x48, "Num8"}, {0x49, "Num9"}, {0x53, "Num."}, {0x4A, "Num-"},
        {0x4E, "Num+"}, {0x37, "Num*"}, {0xB5, "Num/"}, {0x9C, "NumEnter"},
        {0xD2, "Insert"}, {0xD3, "Delete"}, {0xC7, "Home"}, {0xCF, "End"}, {0xC9, "PgUp"}, {0xD1, "PgDn"},
        {0xC8, "Up"}, {0xD0, "Down"}, {0xCB, "Left"}, {0xCD, "Right"},
        {0x39, "Space"}, {0x0F, "Tab"}, {0x1C, "Enter"}, {0x0E, "Backspace"}, {0x3A, "CapsLock"},
        {0x0C, "-"}, {0x0D, "="}, {0x1A, "["}, {0x1B, "]"}, {0x27, ";"}, {0x28, "'"}, {0x29, "`"},
        {0x2B, "\\"}, {0x33, ","}, {0x34, "."}, {0x35, "/"},
        {258, "MMB"}, {259, "Mouse4"}, {260, "Mouse5"}, {261, "Mouse6"}, {262, "Mouse7"}, {263, "Mouse8"},
        {266, "DPadUp"}, {267, "DPadDown"}, {268, "DPadLeft"}, {269, "DPadRight"}, {270, "Start"},
        {271, "Back"}, {272, "LStick"}, {273, "RStick"}, {274, "LB"}, {275, "RB"}, {276, "A (pad)"},
        {277, "B (pad)"}, {278, "X (pad)"}, {279, "Y (pad)"}, {280, "LT"}, {281, "RT"},
    };
}
