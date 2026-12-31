# Settlers 2 10th Anniversary mods + extended editor + Better AI

Mods, a new computer opponent and an extended map editor for **The Settlers II 10th Anniversary**, with the add-on **Vikings** or without it.

> **This is a fan project.** It is free and made by players for players, to bring new features and improvements to a game from 2006 that we still love to play. It is not made, supported or approved by Ubisoft. It contains no files of the game, so you need your own copy.

## [⬇ Download S2_mods.zip](https://github.com/dkpiotr-star/settlers2_10th_mods/releases/latest/download/S2_mods.zip)

The newest version, built by GitHub from the sources on this page ([all versions](https://github.com/dkpiotr-star/settlers2_10th_mods/releases)). Then see [Installation](#installation). You need [Vikings 11758 or the base game 11757, from GOG or the Gold Edition](#which-version-of-the-game).

![A lookout tower with the order "defence"](docs/images/tower_defence.jpg)

- [Requirements](#requirements) · [Installation](#installation) · [The new AI](#the-new-ai) · [New in the game](#new-in-the-game) · [Map editor](#map-editor) · [Game logs](#game-logs-off-by-default) · [Building from source](#building-from-source) · [Contact](#contact-and-contributing)

The mods and the editor are in English by default. Polish is included: set `Language = pl` under `[Mods]` in `bin\s2mods\s2mods.ini`. The game itself is in Polish on the pictures below; it keeps the language of your copy.

## Requirements

| What | Version | Where |
|---|---|---|
| **The Settlers II 10th Anniversary** | Vikings (build 11758, Gold Edition) or the base game (build 11757, GOG or Gold Edition) | your own copy; this project contains no files of the game |
| **Community Patch** (widescreen zoom, lobby) | tested with 2.3 | [S2-modders/Settlers-DNG-Patches](https://github.com/martinconstam/Settlers2-10th-CommunityPack), [releases](https://github.com/S2-modders/Settlers-DNG-Patches/releases) |
| **Widescreen Fix with Fog Fix** | tested with 1.11 | GitHub: [release 1.11](https://github.com/S2-modders/Settlers-DNG-Patches/releases/tag/1.11); the installer with the Fog Fix is on [ModDB](https://www.moddb.com/games/the-settlers-ii-10th-anniversary/downloads/widescreen-fix/) |
| **K. Rebalance Patch** | tested with 1.2.0 | [ModDB](https://www.moddb.com/games/the-settlers-ii-10th-anniversary) |
| **Python**, only for the setup | 3.9 or newer | [python.org](https://www.python.org/downloads/), tick "Add python.exe to PATH" |

The mods can start without the three patches, but they were made and tested together with them. In a network game everybody needs the same patches.

**Community Pack (optional, not tested with these mods).** The [Settlers II Community Pack](https://github.com/martinconstam/Settlers2-10th-CommunityPack) adds sharper textures, better shadows, water and light, and a larger interface. It is a separate project that is installed on top of the Community Patch 2.3; ready ZIPs are on the [page it comes from](https://github.com/gitlgn/Settlers2-10th-CommunityPack/releases). It is made for the base game (`S2DNG.exe`, 11757), so part of it may not work with Vikings. If you try it, install it **before** these mods, because it replaces `bin\d3d9.dll`, and set `Scale = 1.0` under `[UI]` in `bin\d3d9.ini`, because our windows were never tried with a scaled interface.

### Which version of the game

The mods change the running game in memory, at exact places in its code. They fit three programs only. The package is the same for all and sees by itself which one you start:

| Program in `bin` | Works? |
|---|---|
| **Vikings, `S2DNG_addon.exe` 11758, Gold Edition**: 3,084,288 bytes, SHA-256 `091944faf932c30825fb4920d71247c427e75a497ce01fe2540ad8595f655ef9` | **yes** (the Community Patch names the same file as its supported Vikings version) |
| **base game, `S2DNG.exe` 11757, Gold Edition**: 3,031,040 bytes, SHA-256 `3bc844be08d3c15ccf40c0b3dc1ff19a858c01ac48738a441033b352cb1217f1` | **yes**, since 1.8.0 |
| **base game, `S2DNG.exe` 11757 from GOG**: 1,165,312 bytes, SHA-256 `484a8afc396df4ae0e9429b604993dcb5e238f2c0f0fe6d5085ab4620af548b7` | **yes**, since 1.8.1; the extended map editor does not work with the editor from GOG yet |
| disc releases with copy protection, for example an 11758 with 3,252,224 bytes | no, their code lies at other addresses |

In the base game everything works as in Vikings, with one exception: own maps with a Viking country need the add-on.

The version number in the menu is not enough, because the other files show the same one. `SETUP.bat` checks your files and tells you. To check it yourself, open PowerShell in the game folder:

```powershell
Get-FileHash bin\S2DNG*.exe
```

With another version nothing breaks: the mods notice it and stay off. We cannot give you the exe, since it belongs to Ubisoft.

## Installation

1. Install the game (and the add-on with its official patch, if you have it), then the patches from the table above. These mods come **last**.
2. Close the game and back up its `bin` folder.
3. If `bin` has a `d3d9.dll` (Community Patch), rename it to `d3d9_community.dll`. The mods load it.
4. [Download S2_mods.zip](https://github.com/dkpiotr-star/settlers2_10th_mods/releases/latest/download/S2_mods.zip) and extract it into the main game folder, the one with `bin` and `data`.
5. Run `SETUP.bat` there once. In about a minute it makes the new pictures, the 4th opponent and the editor from your own game files.
6. Play as usual. `EDITOR.bat` starts the editor.

`bin\s2mods\s2mods.log` must say "Vikings 11758 (Gold) found, hooks installed" or "base game 11757 (GOG) found, hooks installed" or the same with "(Gold)". No file of the game is changed. If you install a patch again later, it may replace `d3d9.dll`: repeat steps 3 and 4.

### Is the download safe?

Nobody uploads the ZIP by hand. GitHub builds it from the sources you see here, and every release links to the log of its build and names its SHA-256. With the [GitHub CLI](https://cli.github.com/) you can check that your file is the one GitHub built:

```
gh attestation verify S2_mods.zip --repo dkpiotr-star/settlers2_10th_mods
```

This proves where the file comes from. It is not a virus scan, and the files are not signed with a Windows certificate, so Windows or an antivirus program may still warn about them: the mods load through a `d3d9.dll` and change the running game in memory, which such programs do not like. Download only from this page.

## The new AI

![The opponents in the menu, the strongest with three gold stars](docs/images/opponents.jpg)

The 4th opponent, with **three gold stars** and its own commander, is a new AI. Opponents 1 to 3 stay as they were. It gets **no bonus goods or soldiers** and plays by the same rules as you; it only decides better.

**Economy**
- goes for gold, coal and iron early and looks for new ore before the old is used up
- puts farms on fertile soil and builds only where a road can reach a warehouse
- builds at most 4 sawmills and lets mints, mines and breweries rest while their stock is full
- spreads over the free land instead of packing everything around the headquarters

**At sea**
- builds harbours and ships and sends expeditions to land that nobody owns
- builds a barracks next to every new harbour at once, then further ones to claim more of the new land
- sends no new expedition while a neighbour at home is as strong as itself or a guard building at the border stands empty

**War**
- trains generals in one place behind the front, then sends them to the border
- keeps the guard buildings near an enemy manned and leaves those inland empty
- attacks with a large group from several buildings at once instead of two or three men
- chooses targets its soldiers can really reach, takes forts that stand almost empty and goes after players who have become weak
- prefers the building whose land an enemy catapult stands on, and connects what it captured by road
- places catapults where they reach the most enemy buildings, and builds lookout towers for defence

**How good is it?** It is made of rules whose numbers were tuned in many automatic games, computer against computer. It is not a neural network. In a series of 4-hour test games an earlier version did better than the original AI in 11 of 12 games on maps it had not been tuned on, and in 6 of 12 on the maps used for tuning. The present rules fight in a new way and were about as strong as the older ones in direct games. Known weakness: in a cramped country it runs out of room for farms, then its mines lack food and its army stays small.

## New in the game

### Lookout tower with three orders

Click on a tower and choose. The buildings it has an effect on are marked on the map.

| Defence | Guiding catapults | Scouting |
|---|---|---|
| Your soldiers in its range have one more life on your own land. | Your catapults in its range hit far more often. | Shows how many enemy soldiers of which rank are in the buildings around. |
| ![Defence](docs/images/tower_defence.jpg) | ![Guiding catapults](docs/images/tower_catapults.jpg) | ![Scouting](docs/images/tower_scouting.jpg) |

### Bridges

Drawn like a waterway, from a flag at the water to a flag on the other shore. Goods, settlers and soldiers cross, boats still pass below. A bridge costs 4 boards for every field of water.

![A bridge](docs/images/bridge.jpg)

### Traffic, warehouses and tool orders

Key **R** colors the roads: blue is hardly used, green normal, red overloaded. Key **5** gathers goods and soldiers in chosen warehouses or sends them away. Key **8** orders tools: your locksmith works only while there is an order.

![Traffic view, warehouses and tool orders](docs/images/traffic.jpg)

### Economy, statistics and garrisons

Key **6** tells which workshops wait, for what, and what helps. Key **9** shows production, army and building times. Key **1** evacuates or mans military buildings and moves their gold.

![Economy, statistics and garrisons](docs/images/economy.jpg)

### Production limits, stock and priorities

Key **2** stops workshops when there is enough of a good. Key **7** shows all goods with their trend. Key **4** switches between building, production and training with one click.

![Production limits and stock](docs/images/stock.jpg)
![Priorities](docs/images/priorities.jpg)

### And more

Game speed up to x5, flags set along new roads (key **3**), an urgent mark for a building site, a preview of what a building place offers (key **0**), remembered camera places, fish that slowly grow back, unloading of workshops and catapults, and a battle report with charts and a film of the map at the end of a game.

All keys and rules: [README.txt](mods/text/README.txt). Every mod can be switched off in `s2mods.ini`.

## Map editor

`EDITOR.bat` starts Editor+: the game's own editor with buildings, roads, ready countries, undo, start goods and victory goals.

| Players, soldiers and goods | Goals and victory |
|---|---|
| ![Players window](docs/images/editor_players.png) | ![Goals window](docs/images/editor_goals.png) |

The mission text and the goals appear in the game on a scroll:

![Mission text in the game](docs/images/own_goals.jpg)

How to use it: [editor/README.txt](editor/README.txt). Maps with countries are played as a free game in single player, not in network games.

## Game logs (off by default)

The mods can record your games. This is **off** unless you turn it on, and the mods **send nothing**: the files stay on your computer until you share them yourself.

To turn it on, set this in `bin\s2mods\s2mods.ini` and restart the game:

```ini
[Logs]
Enabled = 1
```

Each game then writes two text files to `bin\s2mods\ai_logs`:

| File | Content |
|---|---|
| `ai_*.txt` | what every player owns and builds during the game, and what the computer players fail at |
| `commands_*.txt` | date and time, map size, the orders given in the game, and your mouse clicks in it |

**What for?** Games of good players show where the new AI is weak and help to improve it. If you want to help, close the game, run `bin\s2mods\PACK_LOGS.bat` and attach the ZIP it makes to an [issue](../../issues). The ZIP also contains `s2mods.log` and your `s2mods.ini`. Issues are public, so look at the files first. To delete the logs, delete the folder `ai_logs`.

Recording changes nothing in the game, so in a network game each player decides alone.

## Network games

Everybody needs the same program (all with Vikings or all without) of the same version, the same patches and the same version and settings of these mods. A check code at the start of a game with computer players must be the same on every computer. Network games have hardly been tested, so play a short one first and save often.

## Building from source

| Folder | Content |
|---|---|
| `mods/src` | the loader (`loader.c` becomes `d3d9.dll`) and one `.c` file per mod |
| `mods/text` | settings, descriptions and `.bat` files of the package |
| `editor/src` | Editor+ |
| `looks` | scripts that make the pictures, models and the editor's exe from the player's game (`setup.py` runs them) |
| `tools` | `build.py` builds the package, `check.py` looks for things that must not be published |

Unpack the **x86** version of [w64devkit](https://github.com/skeeto/w64devkit/releases), then:

```
python tools/build.py C:\w64devkit
```

Every mod is built three times: for Vikings from the sources as they are, for the base game with the addresses in `mods/base_11757.txt` (Gold Edition) and `mods/gog_11757.txt` (GOG). The package is then in `dist`. With names at the end, such as `tower bridge`, only these mods are built, into `build`.

For a new version change the number in `mods/src/loader.c` and `mods/src/command_log.c` (the build stops if they differ) and describe it in `mods/text/README.txt`. Run `python tools/check.py` before every push. Pushing a tag with that number, such as `v1.7.0`, makes GitHub build and publish the release (`.github/workflows/release.yml`).

## Contact and contributing

- **A bug, an idea or a question:** open an [issue](../../issues). For a bug, say which version of the mods you have, what you did, and attach `bin\s2mods\s2mods.log`. Issues are public, so look at the file first.
- **You want to change something yourself:** fork this repository, make the change and open a [pull request](../../pulls). For a bigger change open an issue first, so that nobody works in vain. Please do not add files of the game or of other patches.

## License

GPL-3.0-or-later, see [LICENSE](LICENSE). Other people's work is listed in [THIRD_PARTY.md](THIRD_PARTY.md). The Settlers is a trademark of Ubisoft. All rights to the game stay with its owners.
