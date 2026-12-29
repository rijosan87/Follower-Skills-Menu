# Follower Skills Menu

Follower Skills Menu is an SKSE plugin for Skyrim Special Edition and Anniversary Edition (supporting SE 1.5.97, AE 1.6.1170, and AE 1.7.104) that opens the game's own skills menu for a follower, so you can choose their perks the same way you choose yours.

## Features

- **Follower Skills Power:** A new lesser power lets you view nearby followers. Select one to open their skill menu.
- **Dialogue Line:** Ask a follower "Let me see your skills." to open their skills directly.
- **Optional Hotkey:** Open the follower list with a key. It is off by default.
- **Vanilla Skills Menu:** Uses the same constellation screen as your own skills.
- **Their Perks, Their Points:** Followers use their own perk points, never yours. They start with points based on their level, minus perks they already have, and gain one more with each level.
- **Saved Per Playthrough:** Purchased perks and unused points are saved with your SKSE co-save.
- **Perk Overhaul Support:** Works with Ordinator, Vokrii, Adamant, Custom Skills Framework, Constellations, and Experience.
- **Translation Support:** The mod's text can be translated, except the power's description and the release notes.
- **Tested Versions:** Tested in game on SE 1.5.97, AE 1.6.1170, and AE 1.7.104 with vanilla perks. The perk overhauls were tested on AE 1.6.1170 only.

---

## How to Use

1. Find **Follower Skills** in your Magic menu and equip it.
2. Use the power while a follower is nearby.
3. Select a follower and spend their perk points just like you would with your own character.

You can also talk to a follower and pick **Let me see your skills.**

### Hotkey

Set a key on the **Settings** page in SKSE Menu Framework, or edit `Data/SKSE/Plugins/FollowerSkillsMenu.ini` and restart the game. The mod creates this file on first launch.

### Translating

Copy `Interface/Translations/FollowerSkillsMenu_ENGLISH.txt`, change `ENGLISH` to your game language (for example `FollowerSkillsMenu_GERMAN.txt`) and translate the text after each key. Keep the file encoded as UTF-16 LE with BOM.

---

## Known Limitations

- Only followers near you appear in the list, not ones waiting somewhere else. It can show up to eight followers at a time. The dialogue line works for any follower you can talk to.
- Some perks won't do anything for followers. This includes perks tied to player-only actions like lockpicking and crafting, as well as many scripted perks.
- Followers don't gain skill XP, so their skill progress bars remain empty. With Custom Skills Framework, these bars show your own progress instead.
- Skill trees added to the main constellation ring by Custom Skills Framework mods also use your skill levels.
- Followers sharing the same base NPC will share their perks. Unique followers are unaffected.
- Only SE 1.5.97, AE 1.6.1170, and AE 1.7.104 are supported. On other game versions, the menu will remain disabled.

---

## Requirements

- [SKSE64](https://skse.silverlock.org/) for your game version
- [Address Library for SKSE Plugins](https://www.nexusmods.com/skyrimspecialedition/mods/32444)
- SKSE Menu Framework (optional), for the settings and About pages

---

## Building from Source

### Prerequisites

1. **Visual Studio 2022** (v143 toolset) with the **Desktop development with C++** workload.
2. **CMake 3.21** or later.
3. **vcpkg**: Set the `VCPKG_ROOT` environment variable to your vcpkg installation.

### Step 1: Clone the Repository

CommonLibSSE-NG is included as a submodule.

```bash
git clone https://github.com/rijosan87/Follower-Skills-Menu.git
cd Follower-Skills-Menu
git submodule update --init
```

> **Note:** To use another CommonLibSSE-NG checkout, point the `CommonLibSSEPath` environment variable to it.

### Step 2: Configure and Build

1. Open the project folder in **Visual Studio 2022** (`File -> Open -> Folder...`).
2. Visual Studio reads `CMakePresets.json` and `vcpkg.json` and restores the packages.
3. Choose the `Release` or `Debug` preset. One DLL covers all supported game versions.
4. Run **Build All** (`Ctrl + Shift + B`).

### Step 3: Install the Data Files

Copy the contents of `Data` into your mod folder and enable `FollowerSkillsMenu.esp`. The build only copies the DLL. The power and the dialogue line come from the ESP, and the dialogue line also needs the `SEQ` file.

### Automatic Deployment (Optional)

Set one of these environment variables to copy the built DLL after each build:

- `SKYRIM_FOLDER`: Your Skyrim root directory (installs to `<SKYRIM_FOLDER>/Data/SKSE/Plugins`).
- `SKYRIM_MODS_FOLDER`: Your mod manager's mods folder (installs to `<SKYRIM_MODS_FOLDER>/FollowerSkillsMenu/SKSE/Plugins`).

---

## License

This project is licensed under the GNU General Public License v3.0 or later (GPL-3.0-or-later) to comply with CommonLibSSE-NG. See [COPYING](COPYING) for the full text and [licenses](licenses/README.md) for third-party components.
