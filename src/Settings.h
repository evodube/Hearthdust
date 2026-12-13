// Hearthdust - old places puff dust the first time you disturb them.
// Copyright (C) 2026 evodube. GPL-3.0 (LICENSE.txt).
#pragma once

// Data/SKSE/Plugins/Hearthdust.ini, read once when the game starts (the menu page changes and saves it live)
namespace Settings
{
	struct Values
	{
		// [General]
		bool enabled = true;
		bool player = true;     // you disturb the dust
		bool followers = true;  // so do your followers (sitting down)
		bool others = false;    // and every other NPC (sitting down)

		// [Triggers]
		bool sit = true;        // sitting on a chair, bench or throne, lying on a bed
		bool stations = false;  // using an alchemy lab, enchanter, workbench (furniture that's a crafting station)
		bool open = true;       // opening a chest, urn, coffin, barrel, sack
		bool take = true;       // picking up or reading something lying out (a book off a shelf)

		// [Places]
		std::vector<std::string> ancient;   // location keywords that are always dusty (crypts, Dwemer ruins)
		std::vector<std::string> dungeon;   // dusty unless one of livedIn is there as well
		std::vector<std::string> livedIn;   // someone lives there: not dusty (unless it's ancient too)
		std::vector<std::string> never;     // never dusty, ancient or not (homes, inns, shops)
		std::vector<std::string> words;     // a place named with one of these is dusty, when no keyword decides
		bool                     outdoors = false;  // wind and rain keep the outside clean

		// [Puffs]
		float chance = 50.0f;    // percent: each object rolls once, the first time it's disturbed; a miss wasn't dusty
		float size = 1.0f;       // multiplies every puff's size
		int   thickness = 1;     // puffs laid over each other for each disturbed object (1-3)
		float sitDelay = 0.9f;   // seconds after sitting down: the moment you settle into the seat
		float lifetime = 15.0f;  // seconds each puff lasts (the cloud's slowest dust has settled by then)

		// [Sound]
		bool  sound = true;
		float volume = 0.8f;

		// [Settling]
		float settleDays = 21.0f;  // in-game days before a disturbed object has gathered dust again

		// [Footprints]
		bool  prints = true;
		bool  printsPlayer = true;     // your steps leave prints
		bool  printsFollowers = true;  // and your followers'
		float printSeconds = 300.0f;   // how long a print stays (0: the game's own decal lifetime, fDecalLifetime)
		float printSize = 1.0f;
		int   printLook = 0;           // 0: dust scuffed up (light), 1: dust pressed away (dark)
		int   printTurn = 0;           // degrees added to which way the prints point (0, 90, 180, 270)
		bool  swapFeet = false;        // left prints under right feet: should they come out mirrored
		bool  stepDust = false;        // a little dust kicked up with each step (the game's arrow-in-dust puff)

		// [Debug]
		bool debugLog = false;  // every puff, and why a place was or wasn't dusty
	};

	const Values& Get();
	Values&       Edit();  // the menu page: changes apply at once
	void          Load();
	bool          Save();  // writes the values back into Hearthdust.ini, keeping its comments and layout

	std::string Lower(std::string a_s);
}
