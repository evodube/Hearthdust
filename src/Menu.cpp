// Hearthdust - old places puff dust the first time you disturb them.
// Copyright (C) 2026 evodube. GPL-3.0 (LICENSE.txt).
#include "Menu.h"

#include "Dust.h"
#include "Places.h"
#include "Prints.h"
#include "Settings.h"
#include "Touched.h"

#define _SILENCE_CXX17_CODECVT_HEADER_DEPRECATION_WARNING
#include "SKSEMenuFramework.h"

namespace Menu
{
	namespace
	{
		namespace UI = ImGuiMCP;

		// what the page shows about where you are, filled in on the main thread
		struct Snapshot
		{
			bool        has = false;
			bool        dusty = false;
			std::string why;
			std::size_t settling = 0;
			std::string status;
		};
		std::mutex g_snapLock;
		Snapshot   g_snap;
		float      g_clock = 1.0f;

		bool g_dirty = false;

		void Hint(const char* a_text)
		{
			UI::TextDisabled("%s", a_text);
			UI::Spacing();
		}
		void Changed(bool a_changed) { g_dirty |= a_changed; }

		void Test(Dust::Size a_size)
		{
			SKSE::GetTaskInterface()->AddTask([a_size]() { Dust::TestPuff(a_size); });
		}

		void __stdcall Page()
		{
			auto&    v = Settings::Edit();
			Snapshot snap;
			{
				std::scoped_lock l(g_snapLock);
				snap = g_snap;
			}

			UI::SeparatorText("Hearthdust");
			Changed(UI::Checkbox("Hearthdust on", &v.enabled));
			Hint("Old, undisturbed places puff dust the first time something in them is touched.");

			UI::SeparatorText("Here");
			if (snap.has) {
				if (snap.dusty) {
					UI::Text("Dusty: %s", snap.why.c_str());
				} else {
					UI::TextDisabled("Not dusty: %s", snap.why.c_str());
				}
			} else {
				UI::TextDisabled("Load a game to see where you are.");
			}
			Hint("Dungeons, crypts, Dwemer ruins, shipwrecks and places named \"abandoned\", \"ruins\", \"barrow\"... count; homes, inns, "
				 "shops, towns and places people live in (bandit camps, forts, mines) don't. The keyword and name lists are in Hearthdust.ini.");
			Changed(UI::Checkbox("Outdoors too", &v.outdoors));
			Hint("Off: only indoors. Wind and rain keep things outside clean.");

			UI::SeparatorText("What disturbs it");
			Changed(UI::Checkbox("Sitting or lying down", &v.sit));
			Hint("Chairs, benches, thrones, beds and bedrolls: dust from the seat as you settle into it.");
			Changed(UI::Checkbox("Opening containers", &v.open));
			Hint("Chests, urns, coffins, barrels, sacks: dust off the lid or mouth. A locked one puffs once it's opened.");
			Changed(UI::Checkbox("Taking things", &v.take));
			Hint("Picking up or reading something lying out, like a book off a crypt shelf. Never anything dropped (by you or anyone) or put there while playing.");
			Changed(UI::Checkbox("Using crafting stations", &v.stations));
			Hint("Alchemy labs, enchanters, workbenches found in old places.");
			UI::Text("Who:");
			UI::SameLine();
			Changed(UI::Checkbox("You", &v.player));
			UI::SameLine();
			Changed(UI::Checkbox("Followers", &v.followers));
			UI::SameLine();
			Changed(UI::Checkbox("Other NPCs", &v.others));
			Hint("Followers and other NPCs only by sitting or lying down. Other NPCs are off: in their own camp the chairs aren't dusty.");

			UI::SeparatorText("Puffs");
			Changed(UI::SliderFloat("Chance of a puff", &v.chance, 0.0f, 100.0f, "%.0f%%"));
			Hint("Each object rolls once, the first time it's disturbed. A miss just wasn't dusty: it won't puff if you try it again, "
				 "until its dust has settled back. 100: every time. The buttons below always puff.");
			Changed(UI::SliderFloat("Size", &v.size, 0.25f, 3.0f, "x%.2f"));
			Changed(UI::SliderInt("Thickness", &v.thickness, 1, 3));
			Hint("Puffs laid over each other: 2 or 3 for thicker dust (the game's dust is faint in dark crypts).");
			Changed(UI::SliderFloat("Sitting down: puff after", &v.sitDelay, 0.0f, 3.0f, "%.1f s"));
			Hint("The moment you settle into the seat.");
			UI::Text("Try one in front of you:");
			UI::SameLine();
			if (UI::Button("Tiny")) {
				Test(Dust::Size::kTiny);
			}
			UI::SameLine();
			if (UI::Button("Small")) {
				Test(Dust::Size::kSmall);
			}
			UI::SameLine();
			if (UI::Button("Medium")) {
				Test(Dust::Size::kMedium);
			}
			Hint("Anywhere, dusty or not. Close the menu to watch it. Items use the tiny one, chairs and chests the small one, "
				 "thrones, beds and coffins the medium one, each sized to the object.");

			UI::SeparatorText("Sound");
			Changed(UI::Checkbox("On##sound", &v.sound));
			Hint("The game's own dust sounds: a soft whump and the trickle of grit settling for a container, a seat or a crafting "
				 "station, a short rush of dust for something picked up.");
			Changed(UI::SliderFloat("Volume", &v.volume, 0.0f, 1.0f, "%.2f"));

			UI::SeparatorText("Settling");
			Changed(UI::SliderFloat("Dust settles back after", &v.settleDays, 0.0f, 90.0f, "%.0f in-game days"));
			Hint("Each object puffs once, then not again until its dust has settled back. Waiting, sleeping and travel count. 0: every time.");
			UI::Text("%zu objects disturbed and settling", snap.settling);
			UI::SameLine();
			if (UI::Button("Make everything dusty again")) {
				Touched::ForgetAll();
			}

			UI::SeparatorText("Footprints");
			bool printLook = false;
			Changed(UI::Checkbox("On##prints", &v.prints));
			Hint("In dusty places, each step leaves a print on the floor, left and right, pointing the way you walk.");
			UI::Text("Whose:");
			UI::SameLine();
			Changed(UI::Checkbox("You##prints", &v.printsPlayer));
			UI::SameLine();
			Changed(UI::Checkbox("Followers##prints", &v.printsFollowers));
			Changed(UI::SliderFloat("They stay for", &v.printSeconds, 0.0f, 1800.0f, "%.0f s"));
			Hint("0: the game's own decal lifetime (fDecalLifetime, 30 s unless your Skyrim.ini changes it). All prints go when you leave the area.");
			printLook |= UI::SliderFloat("Size##prints", &v.printSize, 0.5f, 2.0f, "x%.2f");
			UI::Text("Look:");
			UI::SameLine();
			if (UI::RadioButton("Light (dust scuffed up)", v.printLook == 0)) {
				v.printLook = 0;
				printLook = true;
			}
			UI::SameLine();
			if (UI::RadioButton("Dark (dust pressed away)", v.printLook == 1)) {
				v.printLook = 1;
				printLook = true;
			}
			printLook |= UI::Checkbox("A little dust kicked up with each step", &v.stepDust);
			if (UI::Button("Leave a pair of prints here")) {
				Prints::Test();
			}
			Hint("At your feet, anywhere. Close the menu to see them.");
			if (UI::CollapsingHeader("If the prints come out turned or mirrored")) {
				UI::Text("Turn them:");
				for (const int deg : { 0, 90, 180, 270 }) {
					UI::SameLine();
					if (UI::RadioButton(std::format("{}##turn{}", deg, deg).c_str(), v.printTurn == deg)) {
						v.printTurn = deg;
						g_dirty = true;
					}
				}
				Changed(UI::Checkbox("Swap left and right", &v.swapFeet));
				Hint("Lay a pair, look, change, lay another. Prints already down stay as they were laid.");
			}
			if (printLook) {
				g_dirty = true;
				SKSE::GetTaskInterface()->AddTask([]() { Prints::Apply(); });
			}

			UI::Separator();
			if (!snap.status.empty()) {
				UI::TextWrapped("%s", snap.status.c_str());
			}
			Changed(UI::Checkbox("Log every puff, and why a place was or wasn't dusty", &v.debugLog));
			Hint("Documents\\My Games\\Skyrim Special Edition\\SKSE\\Hearthdust.log");
			if (UI::Button("Save to Hearthdust.ini")) {
				if (Settings::Save()) {
					g_dirty = false;
				}
			}
			UI::SameLine();
			if (UI::Button("Undo changes")) {
				SKSE::GetTaskInterface()->AddTask([]() {
					Settings::Load();
					Prints::Apply();
				});
				g_dirty = false;
			}
			if (g_dirty) {
				UI::SameLine();
				UI::TextDisabled("(not saved yet: changes last until you quit)");
			}
		}
	}

	void Register()
	{
		if (!SKSEMenuFramework::IsInstalled()) {
			SKSE::log::info("SKSE Menu Framework not installed: settings are in Hearthdust.ini");
			return;
		}
		SKSEMenuFramework::SetSection("Hearthdust");
		SKSEMenuFramework::AddSectionItem("Settings", Page);
		SKSE::log::info("Settings page added to SKSE Menu Framework");
	}

	void Tick(float a_delta)
	{
		g_clock += a_delta;
		if (g_clock < 0.5f) {
			return;
		}
		g_clock = 0.0f;
		Snapshot snap;
		if (auto* pc = RE::PlayerCharacter::GetSingleton(); pc && pc->GetParentCell()) {
			auto* cell = pc->GetParentCell();
			auto* loc = pc->GetCurrentLocation();
			const auto v = Places::Check(cell, loc ? loc : cell->GetLocation());
			snap.has = true;
			snap.dusty = v.dusty;
			snap.why = v.why;
		}
		snap.settling = Touched::Count();
		snap.status = Dust::Status() + "\n" + Prints::Status();
		std::scoped_lock l(g_snapLock);
		g_snap = std::move(snap);
	}
}
