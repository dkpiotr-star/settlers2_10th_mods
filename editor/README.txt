Editor+ (edytor_plus): the game's own map editor with buildings, roads, players and goals

Start: EDITOR.bat in the game folder (after SETUP.bat has run once).
Language of the new windows: [Mods] Language in bin\s2mods\s2mods.ini. The rest is in the language of the game's own editor.
The names of its menus depend on that language, so the keys and positions are given here as well.

1. File > Open: load a map. The players are set at once: 1 = you, the others = computer.
2. Headquarters: edit mode "start positions" (key S). A left click on a field with a red castle sets the start point and the headquarters
   of the next player (1, 2, ... 6). A click on a point that is already on the map puts the headquarters of that player on it.
   The player joins the game and becomes the current player. A right click on a point deletes the headquarters. The last point goes with it.
   A point in the middle of the list stays, so that the numbers of the others do not change: left-click a new place and that player
   moves there. Shift + left click sets only the point, without a headquarters (an ordinary map).
   Other buildings: add object (key A) > Building, on the land of the player. One click = one building.
3. The player you build for: Tools > current player.
4. Roads: edit mode "roads" (key E). Click a flag, then another flag.
   Delete a road: in this mode RIGHT-click it (not on a flag). The whole road between two flags goes.
   Undo: Ctrl+Z, or Tools > "Undo road or building". It undoes roads, buildings and deleted roads one by one, but not
   land, trees and decorations. Opening another map clears the list. There is no redo.
5. Delete: the remove tool (key R) with a small radius. It deletes everything in the circle.
6. Save as: an ordinary name such as land.s2m. Buildings and roads are saved with the map.
7. Tools > "Players, soldiers and goods": choose a player, then who plays it, nation, team and amounts.
   Set the nations before you place buildings. Exactly one player must be human.
   The amounts are saved beside the map in a lua file of the same name (land.lua) if the map has at least one building.
   Your own lines outside the marked block of that file stay.
8. Tools > "Goals and victory": first give the players their headquarters.
   "Add goal", choose what to do, and choose a place or building on the map with the button (Esc cancels).
   Win: destroy a headquarters or everything of a player, defeat all, take a place, destroy a building, collect a good,
   reach a military strength, be stronger than a player, survive for a time, reach a player's border, own ships.
   Lose: time runs out, a building or a place is lost, the headquarters of a chosen player falls.
   All main goals or any one of them can be needed. An optional goal is not needed to win.
   At most 10 lines, 6 of them ways to win. Empty list = the usual victory from the game's menu.
   The mission text appears on a scroll at the start of the game. A map keeps the language of the editor that saved it.

PLAYING SUCH A MAP     Single player > Free game > choose the map > Start.
- Save maps in Documents\S2\maps. If the game was running while you saved, restart it.
- Fog of war comes from the game's menu, and so do the victory conditions unless the map has its own goals. Nations, teams, soldiers and
  goods come from the editor, not from the menu.
- Every player who should be in the game needs a headquarters.
- Rename a map only with "Save as" in the editor, never the file itself.
- Such maps work in single player with these mods (own_maps.dll), not in network games.
