# Other people's work

**The game.** The Settlers II 10th Anniversary and its add-on belong to Ubisoft / Blue Byte. This is a fan project without any connection to them. This repository holds none of the game's files. `SETUP.bat` makes the changed pictures, the opponent list and the editor from the player's own copy. The `sigs_*.h` files hold short byte sequences of the game's code, only to check that the game is the known version before anything is changed in memory. `editor/src/goals.lua` calls the quest functions of the game's own `quests.lua` and lays out its window in the same way.

**The "rc00" file format.** `looks/rc00.py`, `mods/src/gameart.h` and `mods/src/fullmap.h` follow [S2-10th-Anniversary-decrypter](https://github.com/S2-modders/S2-10th-Anniversary-decrypter), which is under this licence:

> MIT License
>
> Copyright (c) 2024 Martin
>
> Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated documentation files (the "Software"), to deal in the Software without restriction, including without limitation the rights to use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of the Software, and to permit persons to whom the Software is furnished to do so, subject to the following conditions:
>
> The above copyright notice and this permission notice shall be included in all copies or substantial portions of the Software.
>
> THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.

The pictures in `docs/images` show the running game with the mods.

**Not included, but they go together with the mods:**

- [Community Patch](https://github.com/S2-modders/Settlers-DNG-Patches) (zocker_160 / S2-modders, GPL-3.0; widescreen zoom and lobby): the loader passes on to it when it is there as `bin\d3d9_community.dll`. Tested with 2.3.
- [K. Rebalance Patch 1.2.0](https://www.moddb.com/games/the-settlers-ii-10th-anniversary): the mods were made and tested with it.
- [Community Pack](https://github.com/martinconstam/Settlers2-10th-CommunityPack) (gitlgn, martinconstam, GPL-3.0; based on the Community Patch): optional, not tested with the mods.
- [Widescreen Fix](https://www.moddb.com/games/the-settlers-ii-10th-anniversary/downloads/widescreen-fix/) (zocker_160) with Fog Fix, an installer by KonradAr.
