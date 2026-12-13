// Hearthdust - old places puff dust the first time you disturb them.
// Copyright (C) 2026 evodube. GPL-3.0 (LICENSE.txt).
#include "Places.h"

#include "Settings.h"

namespace Places
{
	namespace
	{
		constexpr RE::FormID kPlayerBase = 0x00000007;
		constexpr RE::FormID kPlayerFaction = 0x00000DB1;

		// the first keyword of a_loc that's in a_list (lower case), or empty
		std::string FirstOf(const RE::BGSLocation* a_loc, const std::vector<std::string>& a_list)
		{
			if (!a_loc || a_list.empty()) {
				return {};
			}
			for (std::uint32_t i = 0; i < a_loc->numKeywords; ++i) {
				const auto* kw = a_loc->keywords ? a_loc->keywords[i] : nullptr;
				const char* id = kw ? kw->GetFormEditorID() : nullptr;
				if (!id || !*id) {
					continue;
				}
				if (std::ranges::find(a_list, Settings::Lower(id)) != a_list.end()) {
					return id;
				}
			}
			return {};
		}

		// whole words only: "Ruins" matches ruins, "Bruinhold" doesn't
		std::string WordIn(std::string_view a_name, const std::vector<std::string>& a_words)
		{
			std::string word;
			auto        check = [&]() -> bool { return !word.empty() && std::ranges::find(a_words, word) != a_words.end(); };
			for (const char c : std::string(a_name) + " ") {
				if (std::isalnum(static_cast<unsigned char>(c)) || c == '\'') {
					word += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
				} else {
					if (check()) {
						return word;
					}
					word.clear();
				}
			}
			return {};
		}

		std::string NameOf(const RE::BGSLocation* a_loc, const RE::TESObjectCELL* a_cell)
		{
			if (a_loc && a_loc->GetFullName() && *a_loc->GetFullName()) {
				return a_loc->GetFullName();
			}
			if (a_cell && a_cell->GetFullName() && *a_cell->GetFullName()) {
				return a_cell->GetFullName();
			}
			return "an unnamed place";
		}
	}

	Verdict Check(RE::TESObjectCELL* a_cell, RE::BGSLocation* a_location)
	{
		const auto& s = Settings::Get();
		Verdict     v;
		if (!a_cell) {
			v.why = "not in a cell";
			return v;
		}
		const std::string name = NameOf(a_location, a_cell);
		if (!a_cell->IsInteriorCell() && !s.outdoors) {
			v.why = name + ": outdoors (wind and rain keep it clean)";
			return v;
		}
		if (const auto* owner = a_cell->GetOwner(); owner && (owner->GetFormID() == kPlayerBase || owner->GetFormID() == kPlayerFaction)) {
			v.why = name + ": your own place";
			return v;
		}

		// the nearest location that has any of the listed keywords decides; the place's own name ("Abandoned Shack",
		// "Ruins of Rkund") comes before the locations it's part of, so an abandoned house in a city still counts
		auto byKeywords = [&](const RE::BGSLocation* a_loc) -> bool {
			if (auto kw = FirstOf(a_loc, s.never); !kw.empty()) {
				v.why = std::format("{}: {} (never dusty)", NameOf(a_loc, a_cell), kw);
				return true;
			}
			if (auto kw = FirstOf(a_loc, s.ancient); !kw.empty()) {
				v.dusty = true;
				v.why = std::format("{}: {}", NameOf(a_loc, a_cell), kw);
				return true;
			}
			if (auto kw = FirstOf(a_loc, s.livedIn); !kw.empty()) {
				v.why = std::format("{}: {} (lived in)", NameOf(a_loc, a_cell), kw);
				return true;
			}
			if (auto kw = FirstOf(a_loc, s.dungeon); !kw.empty()) {
				v.dusty = true;
				v.why = std::format("{}: {}", NameOf(a_loc, a_cell), kw);
				return true;
			}
			return false;
		};
		if (a_location && byKeywords(a_location)) {
			return v;
		}
		for (const char* n : { a_location ? a_location->GetFullName() : nullptr, a_cell->GetFullName() }) {
			if (n && *n) {
				if (auto w = WordIn(n, s.words); !w.empty()) {
					v.dusty = true;
					v.why = std::format("{}: named \"{}\"", n, w);
					return v;
				}
			}
		}
		int depth = 0;
		for (const auto* loc = a_location ? a_location->parentLoc : nullptr; loc && depth < 8; loc = loc->parentLoc, ++depth) {
			if (byKeywords(loc)) {
				return v;
			}
		}
		v.why = name + (a_location ? ": no dusty keyword or name" : ": no location, and no dusty name");
		return v;
	}

	Verdict Check(RE::TESObjectREFR* a_ref)
	{
		if (!a_ref) {
			return {};
		}
		auto* cell = a_ref->GetParentCell();
		if (!cell) {
			// an item already lifted out of the world as it's picked up: it was within your reach
			auto* pc = RE::PlayerCharacter::GetSingleton();
			cell = pc ? pc->GetParentCell() : nullptr;
		}
		auto* loc = a_ref->GetCurrentLocation();
		if (!loc && cell) {
			loc = cell->GetLocation();
		}
		return Check(cell, loc);
	}
}
