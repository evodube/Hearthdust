// Hearthdust - old places puff dust the first time you disturb them.
// Copyright (C) 2026 evodube. GPL-3.0 (LICENSE.txt).
#pragma once

// Plain C++ (no game code): also built by tools/nifpatch.cpp, to try it on real files outside the game.
#include <cstdint>
#include <string>
#include <vector>

namespace NifPatch
{
	struct Result
	{
		bool                      ok = false;
		std::string               error;        // why it couldn't be patched
		std::vector<std::uint8_t> bytes;        // the patched file
		int                       sequences = 0;
		int                       controllers = 0;  // controllers rewired to run on their own
		int                       widened = 0;      // emitter switch-ons stretched from an instant to a few frames
	};

	// The game's dust bursts (meshes\effects\fxdustburst*.nif) are explosion models: their emitters only run while a
	// controller sequence ("SpecialIdle_AreaEffect") plays them. A temporary effect never starts that sequence, so as
	// they are they'd show nothing. This rewires each emitter straight to the timing the sequence would have fed it,
	// starting when the effect appears and playing once, the way impact effects are made, and empties the sequence's
	// manager so nothing hooks them back. Any mesh with the same make-up works (a dust retexture's copy included).
	// Skyrim SE meshes only (20.2.0.7, BS version 100).
	Result SelfRunning(const std::vector<std::uint8_t>& a_nif);
}
