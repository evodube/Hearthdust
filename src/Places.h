// Hearthdust - old places puff dust the first time you disturb them.
// Copyright (C) 2026 evodube. GPL-3.0 (LICENSE.txt).
#pragma once

// Is where an object stands an old, undisturbed place: a ruin, a tomb, an abandoned house?
namespace Places
{
	struct Verdict
	{
		bool        dusty = false;
		std::string why;  // for the log and the menu page: "Bleak Falls Barrow: LocTypeDraugrCrypt"
	};

	// from the location's keywords (the nearest location that has any of the INI's), then the place's name
	Verdict Check(RE::TESObjectCELL* a_cell, RE::BGSLocation* a_location);
	Verdict Check(RE::TESObjectREFR* a_ref);
}
