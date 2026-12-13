// Hearthdust - old places puff dust the first time you disturb them.
// Copyright (C) 2026 evodube. GPL-3.0 (LICENSE.txt).
#include "Settings.h"

namespace Settings
{
	namespace
	{
		Values g_v;

		const std::filesystem::path kPath = "Data/SKSE/Plugins/Hearthdust.ini";

		std::string Trim(std::string a_s)
		{
			const auto b = a_s.find_first_not_of(" \t\r\n");
			if (b == std::string::npos) {
				return {};
			}
			const auto e = a_s.find_last_not_of(" \t\r\n");
			return a_s.substr(b, e - b + 1);
		}

		// [Section] key = value ; comment  (std::ifstream, so MO2's virtual Data folder works)
		std::map<std::string, std::string> Read(const std::filesystem::path& a_path)
		{
			std::map<std::string, std::string> kv;
			std::ifstream                      f(a_path);
			std::string                        line, section;
			while (std::getline(f, line)) {
				if (const auto c = line.find_first_of(";#"); c != std::string::npos) {
					line.resize(c);
				}
				line = Trim(line);
				if (line.empty()) {
					continue;
				}
				if (line.front() == '[' && line.back() == ']') {
					section = Lower(Trim(line.substr(1, line.size() - 2)));
					continue;
				}
				const auto eq = line.find('=');
				if (eq == std::string::npos) {
					continue;
				}
				kv[section + "." + Lower(Trim(line.substr(0, eq)))] = Trim(line.substr(eq + 1));
			}
			return kv;
		}

		// comma-separated, lower case
		std::vector<std::string> List(const std::string& a_s)
		{
			std::vector<std::string> out;
			std::string              cur;
			for (const char c : a_s + ",") {
				if (c == ',') {
					if (auto t = Trim(cur); !t.empty()) {
						out.push_back(Lower(t));
					}
					cur.clear();
				} else {
					cur += c;
				}
			}
			return out;
		}

		constexpr const char* kAncient = "LocTypeDraugrCrypt, LocTypeDragonPriestLair, LocTypeDwarvenAutomatons, LocTypeFalmerHive, LocTypeCemetery, LocTypeShipwreck";
		constexpr const char* kDungeon = "LocTypeDungeon, LocTypeClearable";
		constexpr const char* kLivedIn =
			"LocTypeBanditCamp, LocTypeForswornCamp, LocTypeWarlockLair, LocTypeVampireLair, LocTypeHagravenNest, LocTypeGiantCamp, "
			"LocTypeMilitaryFort, LocTypeMilitaryCamp, LocTypeStormcloakCamp, LocTypeOrcStronghold, LocTypeMine, LocTypeAnimalDen, LocTypeSprigganGrove";
		constexpr const char* kNever =
			"LocTypePlayerHouse, LocTypeInn, LocTypeStore, LocTypeGuild, LocTypeCastle, LocTypeJail, LocTypeBarracks, LocTypeCity, LocTypeTown, "
			"LocTypeSettlement, LocTypeHabitation, LocTypeFarm, LocTypeLumberMill, LocTypeShip";
		constexpr const char* kWords = "abandoned, ruin, ruins, barrow, tomb, crypt, catacomb, catacombs, sepulcher, mausoleum, ossuary, forgotten, derelict";
	}

	std::string Lower(std::string a_s)
	{
		for (auto& c : a_s) {
			c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
		}
		return a_s;
	}

	const Values& Get() { return g_v; }
	Values&       Edit() { return g_v; }

	void Load()
	{
		g_v = Values{};
		g_v.ancient = List(kAncient);
		g_v.dungeon = List(kDungeon);
		g_v.livedIn = List(kLivedIn);
		g_v.never = List(kNever);
		g_v.words = List(kWords);

		const auto kv = Read(kPath);
		if (kv.empty()) {
			SKSE::log::warn("{} not found or empty: using the defaults", kPath.string());
		}
		auto b = [&](const char* a_key, bool& a_out) {
			if (const auto it = kv.find(a_key); it != kv.end()) {
				a_out = it->second != "0" && Lower(it->second) != "false";
			}
		};
		auto f = [&](const char* a_key, float& a_out, float a_lo, float a_hi) {
			if (const auto it = kv.find(a_key); it != kv.end()) {
				try {
					a_out = std::clamp(std::stof(it->second), a_lo, a_hi);
				} catch (...) {
					SKSE::log::warn("{} = {} isn't a number", a_key, it->second);
				}
			}
		};
		auto i = [&](const char* a_key, int& a_out, int a_lo, int a_hi) {
			if (const auto it = kv.find(a_key); it != kv.end()) {
				try {
					a_out = std::clamp(std::stoi(it->second), a_lo, a_hi);
				} catch (...) {
					SKSE::log::warn("{} = {} isn't a number", a_key, it->second);
				}
			}
		};
		auto l = [&](const char* a_key, std::vector<std::string>& a_out) {
			if (const auto it = kv.find(a_key); it != kv.end()) {
				a_out = List(it->second);  // an empty value empties the list
			}
		};

		b("general.enabled", g_v.enabled);
		b("general.player", g_v.player);
		b("general.followers", g_v.followers);
		b("general.othernpcs", g_v.others);
		b("triggers.sitdown", g_v.sit);
		b("triggers.craftingstations", g_v.stations);
		b("triggers.opencontainer", g_v.open);
		b("triggers.takeitem", g_v.take);
		l("places.ancient", g_v.ancient);
		l("places.dungeon", g_v.dungeon);
		l("places.livedin", g_v.livedIn);
		l("places.never", g_v.never);
		l("places.namewords", g_v.words);
		b("places.outdoors", g_v.outdoors);
		f("puffs.chance", g_v.chance, 0.0f, 100.0f);
		f("puffs.size", g_v.size, 0.1f, 5.0f);
		i("puffs.thickness", g_v.thickness, 1, 3);
		f("puffs.sitdelay", g_v.sitDelay, 0.0f, 5.0f);
		f("puffs.lifetime", g_v.lifetime, 2.0f, 60.0f);
		b("sound.enabled", g_v.sound);
		f("sound.volume", g_v.volume, 0.0f, 1.0f);
		f("settling.days", g_v.settleDays, 0.0f, 3650.0f);
		b("footprints.enabled", g_v.prints);
		b("footprints.player", g_v.printsPlayer);
		b("footprints.followers", g_v.printsFollowers);
		f("footprints.seconds", g_v.printSeconds, 0.0f, 86400.0f);
		f("footprints.size", g_v.printSize, 0.25f, 3.0f);
		i("footprints.look", g_v.printLook, 0, 1);
		i("footprints.turn", g_v.printTurn, 0, 359);
		b("footprints.swapfeet", g_v.swapFeet);
		b("footprints.stepdust", g_v.stepDust);
		b("debug.log", g_v.debugLog);

		SKSE::log::info("Settings: {} | sit {} stations {} open {} take {} | you {} followers {} others {} | {}% chance, size {} x{} | settles in {} days | "
						"footprints {} ({} s)",
			g_v.enabled ? "on" : "OFF", g_v.sit, g_v.stations, g_v.open, g_v.take, g_v.player, g_v.followers, g_v.others, g_v.chance, g_v.size, g_v.thickness,
			g_v.settleDays, g_v.prints, g_v.printSeconds);
	}

	bool Save()
	{
		const auto&                        v = g_v;
		std::map<std::string, std::string> out;  // section.key (lower case) -> value
		auto b = [&](const char* a_key, bool a_v) { out[a_key] = a_v ? "1" : "0"; };
		auto f = [&](const char* a_key, float a_v) { out[a_key] = std::format("{:g}", a_v); };
		auto i = [&](const char* a_key, int a_v) { out[a_key] = std::to_string(a_v); };
		b("general.enabled", v.enabled);
		b("general.player", v.player);
		b("general.followers", v.followers);
		b("general.othernpcs", v.others);
		b("triggers.sitdown", v.sit);
		b("triggers.craftingstations", v.stations);
		b("triggers.opencontainer", v.open);
		b("triggers.takeitem", v.take);
		b("places.outdoors", v.outdoors);
		f("puffs.chance", v.chance);
		f("puffs.size", v.size);
		i("puffs.thickness", v.thickness);
		f("puffs.sitdelay", v.sitDelay);
		b("sound.enabled", v.sound);
		f("sound.volume", v.volume);
		f("settling.days", v.settleDays);
		b("footprints.enabled", v.prints);
		b("footprints.player", v.printsPlayer);
		b("footprints.followers", v.printsFollowers);
		f("footprints.seconds", v.printSeconds);
		f("footprints.size", v.printSize);
		i("footprints.look", v.printLook);
		i("footprints.turn", v.printTurn);
		b("footprints.swapfeet", v.swapFeet);
		b("footprints.stepdust", v.stepDust);
		b("debug.log", v.debugLog);

		// each "Key = value" line is rewritten in place; comments, order, the lists and everything else stay as they are
		std::vector<std::string> lines;
		{
			std::ifstream in(kPath);
			for (std::string line; std::getline(in, line);) {
				lines.push_back(line);
			}
		}
		std::string section;
		for (auto& line : lines) {
			const auto t = Trim(line);
			if (t.empty() || t.front() == ';' || t.front() == '#') {
				continue;
			}
			if (t.front() == '[' && t.back() == ']') {
				section = Lower(Trim(t.substr(1, t.size() - 2)));
				continue;
			}
			const auto eq = t.find('=');
			if (eq == std::string::npos) {
				continue;
			}
			const auto key = Trim(t.substr(0, eq));
			if (const auto it = out.find(section + "." + Lower(key)); it != out.end()) {
				line = key + " = " + it->second;
				out.erase(it);
			}
		}
		if (!out.empty()) {
			SKSE::log::warn("{} settings weren't in Hearthdust.ini (an older copy?) and couldn't be saved", out.size());
		}
		std::ofstream o(kPath, std::ios::trunc);
		for (const auto& line : lines) {
			o << line << "\n";
		}
		o.close();
		if (!o) {
			SKSE::log::error("Couldn't write {}", kPath.string());
			return false;
		}
		SKSE::log::info("Settings saved to {}", kPath.string());
		return true;
	}
}
