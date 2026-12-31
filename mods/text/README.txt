S2 mods 1.8.13 - The Settlers II 10th Anniversary: Vikings (S2DNG_addon.exe 11758, Gold Edition) and base game (S2DNG.exe 11757, GOG or Gold)
Replaces all older versions.

NEW IN 1.8.13: the 4th opponent builds more steadily. Privates no longer walk out of the warehouse and back for hours, which
kept its door busy; building sites are no longer pulled down while their goods are on the way; boards, stone and food go first on
the roads. One crash of the game itself (a sound whose owner is gone) is prevented. Everybody in a network game needs 1.8.13.

NEW IN 1.8.12: the 4th opponent goes to sea. It builds harbours and ships, sends expeditions to land that nobody owns, builds a
barracks next to every new harbour at once and further ones after that. While a neighbour at home is as strong as itself, or a
guard building at the border stands empty, it sends no new expedition. Everybody in a network game needs 1.8.12.

NEW IN 1.8.1: the mods work in the base game, too: in the one sold by GOG and in the one of the Gold Edition (both S2DNG.exe 11757). It
is the same package: it sees by itself which program you start. Own maps with a Viking country can only be played with the Vikings
add-on. The extended map editor does not work with the editor from GOG yet. In a network game everybody needs the same program and
1.8.1. Two crashes of the game itself are fixed: one when somebody works at the upper or lower edge of the map, one when a computer
player gives up land with a building site.

NEW IN 1.7.0: when catapults destroy a lookout tower, its explorer dies in 80 of 100 cases, and his spear is lost with him.
If you demolish the tower yourself, he always comes back. The texts are in English unless you choose Polish. Everybody in a network
game needs 1.7.0.

NEW IN 1.6.9: a scouting tower no longer takes land from your other towers, nor they from it. Click on a tower that defends or guides
catapults: thin dashed lines lead to everything it strengthens now. Everybody in a network game needs 1.6.9.

NEW IN 1.6.8: new rules for the lookout tower. Defence: your soldiers in the range have one more life on your own land and you can
see it, for example 4/4 for a private and 8/8 for a general; their rank stays the same. Guiding catapults: the catapults that stand
in the range hit more often, wherever they shoot. Catapults outside the range are as in the original.
Everybody in a network game needs 1.6.8: it does not go together with 1.6.7 or older.

NEW IN 1.6.7: the lookout tower reaches further: 10 fields for defence and catapults, 17 fields (the whole light blue line) for
scouting. Click on a tower: the buildings it has an effect on are marked on the map. Where the ranges of two of your towers overlap,
only the older one counts. Donkeys are counted at last: in stock, production limits, statistics and the report.
Everybody in a network game needs 1.6.7: it does not go together with 1.6.6 or older.

NEW IN 1.6.6: the 4th opponent wages war in a new way. It keeps the guard buildings near an enemy manned as long as it has soldiers
and sends the free generals there, also while others are out on an attack. It attacks with a large group from several buildings at once instead of two or three men, prefers
the building whose land an enemy catapult stands on, and connects what it has captured to its own country by road. Everybody in a
network game needs 1.6.6: it does not go together with 1.6.5 or older.

NEW IN 1.6.5: the fish are back: with 1.6.4 the bridges had switched them off. Bridges take three times as long to build. Everybody in a network game needs 1.6.5.

NEW IN 1.6.4: bridges. Click a flag at the water: the picture of a bridge stands beside its window. Draw it like a waterway to a flag
on the other shore. A settler comes and builds, 4 boards for every field of water, taken from the nearest warehouse. Then goods,
settlers and soldiers may cross, and boats still pass below. Everybody in a network game needs 1.6.4.

NEW IN 1.6.3: gathering in chosen warehouses no longer empties the others. Only new goods and new soldiers go to the chosen ones.
Goes together with 1.6.2 in a network game.

NEW IN 1.6.2: a new version of the 4th opponent. Generals wait less in the warehouses and man the forts at the border, it aims at forts
its soldiers can really reach, makes more quick raids, finds more ways for its roads and builds more large forts at the border.
Everybody in a network game needs 1.6.2: it does not go together with 1.6.1 or older.

NEW IN 1.6.1: the digits above the letters and those of the numeric keypad (Num Lock on) work together.

NEW IN 1.6: a window of all warehouses (key 5; the traffic view is now on R), unloading of workshops and catapults, a battle report at the
end of a game. The wood limit stops the foresters too. The 4th opponent goes after players who have become weak, takes forts that stand
almost empty, builds only where a road can reach a warehouse, and orders its catapults in time.

NEW IN 1.5: a new version of the 4th opponent. It trains its generals in one place away from the front, attacks more often, looks for
targets it can reach, builds at most 4 sawmills and puts catapults at the border where they reach the most enemy buildings.
For all players: orders for donkeys nobody can deliver no longer hold up builders and soldiers.

NEW IN 1.4: your locksmith works only while there is a tool order (key 8). The geologist tour is gone.

INSTALLATION
You need: The Settlers II 10th Anniversary: Vikings (build 11758, Gold Edition) or the base game (build 11757, GOG or Gold Edition)
(the exe files of the first disc releases do not work: the mods stay off; SETUP.bat tells which one you have), and Python 3.9 or newer from python.org for step 4 (tick "Add python.exe to PATH").
Made and tested with these patches, install them first: Community Patch 2.3 (https://github.com/S2-modders/Settlers-DNG-Patches),
Widescreen Fix with Fog Fix 1.11 (link on the same page) and K. Rebalance Patch 1.2.0 (ModDB).
1. Close the game and back up the "bin" folder.
2. If there is a file d3d9.dll in "bin" (Community Patch), rename it to d3d9_community.dll. The mods load it. They work without it, too.
3. Extract the ZIP into the main game folder (the one with "bin" and "data").
4. Double-click SETUP.bat there. It makes the new pictures, the 4th opponent and the map editor from your own game files, which takes
   about a minute, and changes no file of the game. Without this step the 4th opponent is missing.
5. Start the game. bin\s2mods\s2mods.log must say "Vikings 11758 (Gold) found, hooks installed"
   or "base game 11757 (GOG) found, hooks installed" or the same with "(Gold)".

MAP EDITOR     EDITOR.bat starts Edytor+, the game's own editor with buildings, roads, players and goals. 
               Description: bin\s2mods\EDITOR.txt. Its maps start from Single player > Free game; not in network games.

OPPONENTS
1 to 3 (Weak, Normal, Strong)  the original AI with the settings of the K. Rebalance Patch.
                               Use them if there are problems with the new one.
4 (three gold stars)           the new AI. It gets no bonus goods or soldiers.
The new AI goes for gold, coal and iron early, looks for new ore before the old is used up, puts farms on fertile soil, trains
generals behind the border, keeps its soldiers near the enemy and builds lookout towers with the order "defence".
A saved game remembers its opponents: a game with the 4th one needs these mods to go on.
Growing fish, the goods a flag can hold ([Traffic] FlagLimit: 6 as in the original, 8 is possible) and the new lookout tower are rules of the game and therefore apply to every player.

GARRISON WINDOW
Icons at the top      building type; "All" shows all four
Show                  only buildings on screen, or the whole map
Gold                  unload to the flag, or straight to the nearest warehouse
Buttons in a row      evacuate or man the building, stop or allow coins, unload the coins
                      (red background: building evacuated or coins stopped)
Buttons at the bottom the same for all listed buildings, including those on other pages
Click on a row        moves the camera to the building and opens its normal window
The number in a row is the number above the building on the map. Gold ring: there are coins in the building.
Point at a button to see what it does at the bottom of the window. Drag the stone title bar to move the window.
The window has no graphics of its own: it reads them from your game (data\gfx).

F11        evacuate all military buildings / man them again; Shift+F11 only those more than 24 fields from an enemy
V          game speed x1 to x5

THE KEYS       1 garrisons   2 production limits   3 flags along roads   4 priorities
               5 warehouses: gather, send away   R traffic   6 economy   7 goods and trends   8 tool orders   9 statistics   0 site preview

FISHER         Click on one of your fishers: its range, the fish in the water (small, medium, large) and their number.
FISH GROW BACK Slowly, up to 7 in a field, also in empty fields next to fields that still have fish.
               One hut with enough water stays busy; several side by side still empty the water.
Key 2          PRODUCTION LIMITS. For each good: stop its workshops at so many in the warehouses, start again below
               so many. The limit for wood stops the foresters too. Hold an arrow to go faster, Shift = ten at a time.
Key 3          FLAGS ALONG NEW ROADS on / off (off at the start). You draw the road, the flags are set when it is done.
Key 4          PRIORITIES. One click for Balanced, Training, Production or Expansion: sets the distribution of goods
               and the order for carriers. "My settings" brings back what you had before the first click.
URGENT SITE    Click on a building under construction: "Make urgent" above it. Free boards and stone go there first.
               The mark is gone when the building is finished; click again to stop. After loading a saved game the marks
               have to be set again.

Key 5          WAREHOUSES AND HEADQUARTERS. Goods and soldiers of each. Every click on a picture goes one step on: takes no more, carried
               away, all new ones go here, as usual. Several stores can be chosen. What the others hold stays there, unless you click "carried away".
               "Show" moves the camera to the store. More than five stores: pages 1, 2, 3 at the top.
UNLOAD         Button in the window of your catapult, mint, smeltery, smithy and locksmith: it stops, its goods go to the flag and what
               finds no place there to the nearest warehouse. Use it before you pull the building down.
BATTLE REPORT  Button on the parchment at the end of a game: summary, charts, goods made, the course of the war, a film of the map.
Key R          TRAFFIC. Soft bands on the roads: blue = hardly used, green = normal, yellow and red = the carrier never rests
               or goods pile up. A number tells how many goods wait at a flag. Ctrl + R moves the camera to the
               worst flag, again: to the next one. A flag can hold 8 goods instead of 6: [Traffic] FlagLimit.
Key 6          ECONOMY. Advice: which workshops wait, for what, how much of the time, and what helps. Deposits: what is
               left for each mine and fisher, the poorest first; "Pull down" needs a second click.
Key 7          GOODS IN STOCK. All goods with their trend, a chart of the chosen one, and how much lies in which warehouse.
Key 8          TOOL ORDERS. Say how many of each tool (Shift = five at a time); your locksmith is stopped as soon as it is built,
               starts with an order and stops again when it is done. Iron and boards come to it only then, so the first tool takes a while.
               With several locksmiths as many work as tools are left to make. Orders are not kept in saved games: after loading the
               locksmith is stopped, order again. The locksmiths of computer players work as before.
               Without this: [Tools] OnlyOnOrder = 0 in s2mods.ini.
Key 9          STATISTICS. Production of the last ten minutes and in all, time at work, soldiers by rank, strength,
               military buildings won and lost, how long building takes. Counted from the start or from loading.
LOOKOUT TOWER  It has a new job. It no longer widens the view; it costs 4 boards and 4 stones and still needs its explorer.
               Click on it: you see its range and, in its window, three orders to choose from. The range is
               10 fields (red) for defence and catapults and 17 fields (light blue) for scouting. The buildings it has an
               effect on have a small round badge above the roof: green chevrons for defence, a cross-hair for your
               catapults. A scouting tower shows the soldiers there instead.
               Thin dashed lines lead there from a tower that works.
               Where the ranges of two of your towers overlap, only the older one counts; its part has a grey line. So nothing
               ever gets two bonuses. Scouting strengthens nobody and overlaps with everything.
               Defence: your soldiers in the range have one more life on your own land (private 4/4, general 8/8).
               Guiding catapults: your catapults that stand in the range hit as if their target were at half the distance.
               Scouting: enemy military buildings in the range show how many soldiers of which rank are inside.
               A new order takes 3 minutes of the game; until then the tower does nothing. Your towers must stand at least
               17 fields apart (the light blue line shows from where the next one may stand), closer the icon in the build menu is crossed out. Catapults shoot at towers too: the second
               hit brings one down, 1 board and 1 stone are left. In 80 of 100 cases the explorer dies and his spear is lost,
               otherwise he walks back to a warehouse. He always comes back when you demolish the tower yourself.
BUILD MENU     Beside it a small window tells what the place offers: trees, room for new ones, stones, fish, free fields.
               key 0 or the cross switches it off, key 0 on again. Ores stay the geologist's secret.
CAMERA         Ctrl + 1..9 remembers a place, Shift + 1..9 goes back there (until the game is closed).

COMMANDERS     The strongest computer player has three gold stars and a commander of its nation as its picture in the menu.

DIGITS         Those above the letters and those of the numeric keypad are the same key. They do nothing with Ctrl, Shift or Alt held, and while you type in the chat or name a saved game.
               Should they not react at all: [Mods] DigitsWhileTyping = 1 in s2mods.ini.
HAZE           Not part of this package. The Fog Fix that comes with the Widescreen Fix (zocker_160, KonradAr) removes the haze in the distance.

LANGUAGE   [Mods] Language in s2mods.ini: en (the default), pl, or auto = Polish when the game itself is in Polish.

SETTINGS   bin\s2mods\s2mods.ini explains them. Enabled = 0 switches a single mod off.

NETWORK GAMES
Every player installs in this order: the same version of the game, the same K. Rebalance Patch 1.2.0 (not included), and this package
in the same version with the same settings. A check code appears at the start of a game with
computer players and must be the same on every computer. Not tested online yet: play a short game first, and save often.

LOGS OF GAMES (off by default). On: [Logs] Enabled = 1 in s2mods.ini. In bin\s2mods\ai_logs there are then two files per game, also in a network game. ai_*.txt: what every player owns and builds.
commands_*.txt: the orders in the game and this player's mouse clicks. They stay on your computer, the mods send nothing. To share them, close
the game and double-click bin\s2mods\PACK_LOGS.bat: it makes S2_logs_<date>.zip in the same folder. Each player packs their own.
s2mods.log: useful when something goes wrong.

REMOVAL
Delete from bin: d3d9.dll, edytor_plus.dll, edytor_plus.exe, s2mods and s2mods_setup. Rename d3d9_community.dll, if there is one, back to d3d9.dll.
Delete SETUP.bat and EDITOR.bat.

LICENSE
Mods: GPL-3.0 (LICENSE.txt), other people's work: THIRD_PARTY.txt. The sources are on the page where you got this package.
The files in s2mods\data and bin\edytor_plus.exe are made by SETUP.bat from your game's own files. Do not publish them.
