// Hearthdust - old places puff dust the first time you disturb them.
// Copyright (C) 2026 evodube. GPL-3.0 (LICENSE.txt).
#pragma once

// The puffs themselves: the game's own falling-dust bursts, set off the way its dust traps do (its FXdustDrop
// explosions: no force, no damage, nothing but the dust), sized to the object, with its falling-dust sound.
namespace Dust
{
	enum class Kind
	{
		kSeat,       // sat or lay on: dust from under whoever sat down
		kStation,    // a crafting station used: off its top
		kContainer,  // opened: off its lid or mouth
		kItem        // picked up or read: from where it lay
	};

	enum class Size
	{
		kTiny,
		kSmall,
		kMedium,
		kCount
	};

	// game data loaded: makes the self-running dust meshes from the game's own and finds the falling-dust sound
	void Prepare();

	// where and how big a puff is, worked out from the object as it stands (a picked-up item is measured as it's
	// activated, before it leaves the shelf), and played a moment later
	struct Plan
	{
		RE::TESObjectCELL* cell = nullptr;
		RE::TESWorldSpace* world = nullptr;  // outdoors only
		RE::NiPoint3       pos;
		Size               size = Size::kSmall;
		float              scale = 1.0f;
		float              spread = 0.0f;  // how far extra layers sit off each other
		float              loud = 1.0f;
		bool               quick = false;  // an item: a quick puff the moment it's lifted, before the haze builds
		RE::NiPoint3       quickPos;
		float              quickScale = 1.0f;
		Kind               kind = Kind::kItem;
		RE::FormID         id = 0;
		std::string        what;  // for the log
		std::string        shape;
	};
	Plan PlanFor(RE::TESObjectREFR* a_ref, Kind a_kind, RE::Actor* a_by = nullptr);
	void Play(const Plan& a_plan);  // main thread

	// main thread: a puff off a_ref (a_by: whoever disturbed it, for sitting down)
	void Puff(RE::TESObjectREFR* a_ref, Kind a_kind, RE::Actor* a_by = nullptr);

	// the same after a_delay seconds of unpaused time (sitting down: the moment they settle into the seat)
	void PuffLater(RE::TESObjectREFR* a_ref, Kind a_kind, RE::Actor* a_by, float a_delay);

	// main thread, every frame the game isn't paused
	void Update(float a_delta);

	// the menu page: a puff on the floor in front of you, anywhere
	void TestPuff(Size a_size);

	// the menu page: whether the meshes and the sound were found
	std::string Status();

	const char* Name(Kind a_kind);
}
