// Hearthdust - old places puff dust the first time you disturb them.
// Copyright (C) 2026 evodube. GPL-3.0 (LICENSE.txt).
#pragma once

// The page in SKSE Menu Framework (if it's installed): every setting changed live and saved to the INI, whether the
// place you're standing in counts as dusty (and why), test puffs in front of you, and a button to make everything
// dusty again.
namespace Menu
{
	void Register();

	// main thread: refreshes what the page shows about where you are
	void Tick(float a_delta);
}
