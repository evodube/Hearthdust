# Hearthdust

An SKSE plugin for Skyrim SE 1.5.97, AE 1.6.x and 1.7.x: in ruins, tombs and abandoned places, things puff dust the
first time they're disturbed, and your steps leave footprints in the dust.

| What | Where the dust comes from | Burst |
|---|---|---|
| Sitting on a chair, bench or throne, lying on a bed or bedroll | from under whoever sat down, as they settle in (`SitDelay`) | small, medium for thrones and beds |
| Opening a chest, urn, coffin, barrel or sack | its lid or mouth | tiny, small or medium by size |
| Picking up or reading something lying out (a book off a shelf) | where it lay, at once | the game's arrow-in-dust impact (a quick puff with specks of grit) |
| Using a crafting station (off by default) | its top | small or medium |

- **The puff** is the game's own falling-dust burst (`meshes\effects\fxdustburst{tiny,sm,med}.nif`, what a dust trap
  leaves on the floor: a quick ring of dust and a slow cloud that drifts and settles), set off the way the dust traps
  set it off: the game's own `FXdustDrop{Tiny,Sm,Med}Explosion` (Skyrim.esm 01A13F, 01A13C, 01A13B: no force, no
  damage, no light, sound or knockdown, nothing but the dust), placed where the dust goes (`CreateReferenceAtLocation`,
  as `PlaceAtMe` places one) and scaled to the object's footprint, measured from its bounds turned the way it stands.
- **Should those explosions be missing**, a temporary effect (`BSTempEffectParticle`) of a patched copy stands in.
  The burst meshes are explosion models: their emitters only run while a controller sequence plays them.
  `src/NifPatch.cpp` rewires each emitter straight to the timing the sequence would have fed it, the way impact-effect
  meshes are made, and empties the sequence's manager; at startup the game's own copies are read from its archives,
  patched, and written to `Data\meshes\Hearthdust\dustpuff_*.nif` (MO2: the overwrite folder) when they've changed.
  Nothing of Bethesda's ships with Hearthdust. The log says, a second after each of the first few puffs, whether it
  loaded and how many dust particles it's throwing.
- **The sound** is the game's own dust sounds (Skyrim.esm): for a container, a seat or a crafting station
  `AMBDustDropImpactSD` (03E5D4, the soft whump of a dust trap's dust landing) with `AMBDustDropDebrisSD` (03E5D0, the
  trickle of grit settling); for an item `FXDustASD` (055871, a rush of dust), faded out after 1.5 s so it's a puff, not
  a pour. Each keeps the game's own 3D falloff and volume category; should a record be missing, one of its files
  plays straight from the archive.
- **Dusty places** come from the location's keywords: the nearest location with any of the INI's lists decides
  (`Never`, then `Ancient`, then `LivedIn`, then `Dungeon`); when the place's own location has none, a word in its name
  ("Abandoned", "Ruins", "Barrow"...) makes it dusty, before the locations it's part of are checked (so an abandoned
  house in a city counts). Indoors only by default; your own home never.
- **Not every object is thick with dust**: `[Puffs] Chance` (50% by default) is rolled once per object, the first time
  it's disturbed; a miss counts as disturbed all the same, so trying it again doesn't re-roll until its dust has
  settled back.
- **Each object puffs once**, then not again until its dust has settled back (`[Settling] Days`, 21 by default). Kept
  in the SKSE co-save (`src/Touched.cpp`). Objects made while playing (anything dropped, by you or anyone, things
  scripts and mods place) never puff: only what was placed in the world from the start.
- **Containers** puff on being activated (unlocked), on their menu opening (covers one that's just been lockpicked),
  or on something being taken from them straight into your pack (QuickLoot).
- **Footprints** (`src/Prints.cpp`): in dusty places each footstep of yours (and your followers') leaves a print,
  left and right, pointing the way you walk, for `[Footprints] Seconds` (300 by default). The game's footstep events
  (`BGSFootstepEvent`, queued: they can come off the main thread) say when a foot lands; the print is a decal laid by
  `BGSImpactManager::PlayImpactEffect` (what Papyrus `PlayImpactEffect` uses), cast 60 units down from a helper node
  (`HearthdustPrint`) put just above the sole and turned to the walker's heading. Its texture set, impact data and
  impact data set (every floor material but water) are made with `IFormFactory` when the game loads: no plugin. The
  game gives decals `fDecalLifetime` (30 s by default); every half second the prints among `BGSDecalManager`'s decals
  (found by their texture set) get their lifetime raised to `Seconds`, and nothing else is touched. Turn and swap
  settings put the prints right should they come out rotated or mirrored.
- **The print textures** (`data/textures/Hearthdust/print_{l,r}.dds` and `_n` normal maps) are Hearthdust's own, made
  by `tools/make_prints.py`: white with the print in the alpha (the decal's colour tints it light or dark), a leather
  boot sole with the ball and heel pressed hardest, the arch on the inside, dust pushed up round the edge.
- **SKSE Menu Framework page** (optional): every setting live, saved back into the INI; whether the place you're in
  counts as dusty and why; test puffs of each size in front of you; a pair of prints at your feet; a button to make
  everything dusty again.

## Layout

- `src/Events.cpp`: what disturbs the dust (furniture, activate, container-changed and menu events)
- `src/Places.cpp`: is this place dusty, and why
- `src/Dust.cpp`: making the meshes, sizing and spawning the puffs, the sound, sitting down's delay
- `src/NifPatch.cpp`: the mesh patch (no game code; also used by `tools/nifpatch.cpp`)
- `src/Prints.cpp`: footprints: the print forms, footsteps, laying and keeping the prints
- `src/Touched.cpp`: what's been disturbed and when, co-save
- `src/Menu.cpp`: the SKSE Menu Framework page (`extern/SKSEMenuFramework`, MIT)
- `tools/nifpatch.cpp`: the mesh patch on a real file, outside the game:
  `g++ -O2 -std=c++20 -Isrc tools/nifpatch.cpp src/NifPatch.cpp -o tools/nifpatch`
- `tools/make_prints.py`: makes the footprint textures (`python3 tools/make_prints.py`, numpy)

## Building

CI (`.github/workflows/build.yml`) compiles every push. The installable package goes to the `dist` branch when the
workflow is run by hand or a commit message says `[dist]`.

GPL-3.0 (LICENSE.txt).
