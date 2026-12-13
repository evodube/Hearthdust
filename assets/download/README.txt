Hearthdust - old places puff dust the first time you disturb them
by evodube

In ruins, tombs and abandoned places, things puff dust the first time they're touched:

  Sitting down       chairs, benches, thrones, beds and bedrolls: dust from the seat as you settle into it
  Opening            chests, urns, coffins, barrels and sacks: dust off the lid or mouth
  Taking things      a book off a crypt shelf, a goblet off a table: a quick puff from where it lay
  Crafting stations  alchemy labs, enchanters, workbenches (off by default)

And your steps leave footprints: in the same dusty places, each step of yours and your followers' leaves a boot print
on the floor, left and right, pointing the way you walk, like crossing a room nobody has walked in for years. They stay
for 5 minutes (or as long as you like) and go when you leave the area. Light prints (dust scuffed up) or dark ones (dust
pressed away), and optionally a little dust kicked up with each step.

- The dust is the game's own falling-dust burst, set off the way its dust traps set it off (a harmless dust
  explosion: no force, no damage): a quick puff, then a slow cloud that drifts and settles. Each puff is sized to
  the object, with the game's own dust sounds: a soft whump and the trickle of grit settling, or a short rush of
  dust for something you pick up.
- Not everything old is thick with dust: there's a 50% chance (adjustable) that an object puffs, rolled once the
  first time you disturb it. One that doesn't won't puff if you try it again.
- Each object puffs once. The dust settles back over 21 in-game days (waiting, sleeping and travel count); then it
  can puff again.
- Dusty places: Nordic tombs, Dwemer ruins, Falmer hives, catacombs, shipwrecks, dungeons nobody lives in, and places
  named "Abandoned", "Ruins", "Barrow" and the like. Not homes, inns, shops, towns, or places people live in
  (bandit camps, forts, mines, Forsworn camps), and never your own home. Indoors only, unless you turn on Outdoors.
- Your followers raise dust too when they sit or lie down. Other NPCs don't, unless you turn it on.
- A locked container puffs once it's picked and opens. Taking from a container with QuickLoot counts as opening it.
  Nothing dropped (by you or anyone) or put there while playing ever puffs: only what was there from the start.
- Footprints need no plugin: Hearthdust makes the print decals when the game loads. Only Hearthdust's own prints last
  longer than the game's decals (fDecalLifetime); blood and other decals are left alone.
- Dust retextures carry over: the puffs are made from whatever copy of the game's dust burst your load order has.
  When the game starts, Hearthdust makes its own copies of the dust burst meshes (so they play as puffs) in
  Data\meshes\Hearthdust\ (MO2: the overwrite folder). Nothing of Bethesda's ships with Hearthdust.

Settings: Data\SKSE\Plugins\Hearthdust.ini, or live in game on the Hearthdust page of SKSE Menu Framework (if you have
it): every setting changes at once, it shows whether the place you're in counts as dusty and why, it has buttons to
try each puff in front of you and to leave a pair of prints at your feet, and one to make everything dusty again. Which location keywords and place names count
as dusty are lists in the INI.

Requirements: SKSE64 and Address Library for SKSE Plugins. Skyrim SE 1.5.97, AE 1.6.x and 1.7.x (Steam and GOG). Not VR.

Hearthdust is free software under the GNU GPL 3.0 (LICENSE.txt, next to this file).
Source: https://github.com/evodube/Hearthdust
