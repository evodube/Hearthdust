// Hearthdust - old places puff dust the first time you disturb them.
// Copyright (C) 2026 evodube. GPL-3.0 (LICENSE.txt).
#pragma once

// The objects already disturbed, and when. Each puffs once, then lets the dust settle back over the INI's
// [Settling] Days before it can puff again. Kept in the SKSE co-save.
namespace Touched
{
	// true the first time (or once it's dusty again), and marks it disturbed now; false while it's still settling
	bool Disturb(RE::TESObjectREFR* a_ref);

	// in-game days since it was last disturbed, or a negative number if it's dusty
	float DaysSince(RE::FormID a_ref);

	std::size_t Count();
	void        ForgetAll();  // the menu page: everything is dusty again

	void RegisterSerialization();
}
