// Hearthdust - old places puff dust the first time you disturb them.
// Copyright (C) 2026 evodube. GPL-3.0 (LICENSE.txt).
#pragma once

// Footprints in the dust: in dusty places, each footstep of yours (and your followers') leaves a print on the floor,
// left and right, pointing the way you walk, that stays for the INI's [Footprints] Seconds.
//
// The game's own footstep events say when a foot lands; the print is a decal laid by the game's impact system
// (BGSImpactManager::PlayImpactEffect, what Papyrus PlayImpactEffect uses), cast down from a small helper node set
// under the foot and turned to the walker's heading. Its texture set, impact data and impact data set (every floor
// material) are made when the game loads: no plugin. The textures (data\textures\Hearthdust\print_*.dds) are
// Hearthdust's own, made by tools/make_prints.py.
namespace Prints
{
	// game data loaded: makes the print forms and starts listening for footsteps
	void Init();

	// main thread, every frame the game isn't paused: lays the steps that landed, keeps the prints as long as asked
	void Update(float a_delta);

	// the menu page: a pair of prints at your feet, anywhere
	void Test();

	// the menu page changed the size, look or step dust: puts it on the print forms
	void Apply();

	// the menu page: whether the forms were made, and how many prints are on the ground
	std::string Status();
}
