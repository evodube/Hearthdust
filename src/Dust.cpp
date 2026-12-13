// Hearthdust - old places puff dust the first time you disturb them.
// Copyright (C) 2026 evodube. GPL-3.0 (LICENSE.txt).
#include "Dust.h"

#include "NifPatch.h"
#include "Settings.h"

#include <cstring>

namespace Dust
{
	namespace
	{
		constexpr int kSizes = static_cast<int>(Size::kCount);

		// the game's falling-dust bursts (what a dust trap leaves on the floor), small to big
		constexpr std::array<const char*, kSizes> kSuffix = { "tiny", "sm", "med" };
		// the made copies, which run on their own: Data\meshes\Hearthdust\ (MO2: the overwrite folder)
		constexpr const char* kOutFolder = "meshes\\Hearthdust";

		// the game's own dust sounds (Skyrim.esm), each with its own falloff and volume category:
		//   a whump: AMBDustDropImpactSD, a dust trap's dust landing
		//   a trickle: AMBDustDropDebrisSD, grit settling after it
		//   a rush: FXDustASD, dust pouring (6-7 s long: an item's is faded out after a moment, a puff, not a pour)
		enum class Snd
		{
			kWhump,
			kTrickle,
			kRush,
			kCount
		};
		constexpr int                               kSnds = static_cast<int>(Snd::kCount);
		constexpr std::array<RE::FormID, kSnds>     kSoundID = { 0x03E5D4, 0x03E5D0, 0x055871 };
		constexpr std::array<const char*, kSnds>    kSoundName = { "whump", "trickle", "rush" };
		// should a record be missing or changed: one of its files straight from the archive
		constexpr std::array<const char*, kSnds> kSoundFile = { "sound\\fx\\amb\\dustdrop\\impact\\amb_dustdrop_impact_01.wav",
			"sound\\fx\\amb\\dustdrop\\debris\\amb_dustdrop_debris_01.wav", "sound\\fx\\fx\\dust\\a\\fx_dust_a_01.wav" };
		constexpr float kRushLength = 1.5f;  // seconds of an item's rush before it fades

		// the dust burst mesh's ring is about this wide at scale 1 (game units)
		constexpr float kRingWidth = 50.0f;
		// ...and rises from a hidden cylinder 14 to 2 units below the burst's centre: on a shelf or a seat it's
		// lifted this much (times its scale) so the dust comes off the surface, not from under it. A container's
		// isn't: from just inside an urn's mouth or a chest's lid is right.
		constexpr float kRingDepth = 13.0f;

		// an item's quick puff: the game's own arrow-in-dust impact, a dense puff with a few specks of grit that shows
		// at once (the burst's haze takes a second or two to build)
		constexpr const char* kQuickPuff = "Effects\\ImpactEffects\\ImpactArrowDust01.nif";

		// the game's own dust-trap explosions (Skyrim.esm): exactly the bursts above, played as the traps play them,
		// with no force, damage, light, sound or knockdown. Only if they're missing does the patched copy stand in.
		constexpr std::array<RE::FormID, kSizes> kExplosionID = { 0x01A13F, 0x01A13C, 0x01A13B };  // FXdustDrop{Tiny,Sm,Med}Explosion
		std::array<RE::BGSExplosion*, kSizes>    g_explosion{};

		std::array<std::string, kSizes> g_model;       // what's spawned, under meshes\ //
		std::array<bool, kSizes>        g_made{};      // our self-running copy (else the game's own, which may not show)
		std::array<RE::BGSSoundDescriptorForm*, kSnds> g_sound{};
		std::string                                    g_soundNote = "not looked for yet";

		// sounds to fade out after a moment (an item's rush)
		struct Fade
		{
			RE::BSSoundHandle handle;
			float             left;
		};
		std::vector<Fade> g_fades;

		// the first few puffs are looked at a second after they appear, and the log says whether their mesh loaded and
		// how much dust it's throwing: if puffs don't show, the log says why without the debug setting
		struct Probe
		{
			RE::NiPointer<RE::BSTempEffectParticle> fx;   // a patched-mesh puff
			RE::ObjectRefHandle                     ref;  // or a dust explosion
			std::string                             model;
			float                                   left;
		};
		std::vector<Probe> g_probes;
		int                g_probed = 0;

		int CountParticles(RE::NiAVObject* a_obj, int& a_systems)
		{
			if (!a_obj) {
				return 0;
			}
			int n = 0;
			if (auto* ps = netimmerse_cast<RE::NiParticleSystem*>(a_obj)) {
				++a_systems;
				if (auto& data = ps->GetParticlesRuntimeData().particleData) {
					n += data->GetActiveVertexCount();
				}
			}
			if (auto* node = a_obj->AsNode()) {
				for (auto& child : node->GetChildren()) {
					n += CountParticles(child.get(), a_systems);
				}
			}
			return n;
		}

		struct Pending
		{
			RE::ObjectRefHandle ref;
			RE::ActorHandle     by;
			Kind                kind;
			float               left;
		};
		std::vector<Pending> g_pending;

		float Rand(float a_lo, float a_hi)
		{
			thread_local std::mt19937 rng{ std::random_device{}() };
			return std::uniform_real_distribution<float>(a_lo, a_hi)(rng);
		}

		std::vector<std::uint8_t> ReadGameFile(const std::string& a_resPath)
		{
			RE::BSResourceNiBinaryStream st(a_resPath.c_str());
			if (!st.good() || !st.stream) {
				return {};
			}
			const std::uint32_t       total = st.stream->totalSize;
			std::vector<std::uint8_t> b(total);
			if (total == 0 || !st.read(b.data(), total)) {
				return {};
			}
			return b;
		}

		std::vector<std::uint8_t> ReadDisk(const std::filesystem::path& a_path)
		{
			std::ifstream f(a_path, std::ios::binary);
			return { std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>() };
		}

		// a yaw about the world's up axis: the bursts are made upright
		RE::NiMatrix3 Yaw(float a_angle)
		{
			RE::NiMatrix3 m;
			const float   c = std::cos(a_angle), s = std::sin(a_angle);
			m.entry[0][0] = c;
			m.entry[0][1] = -s;
			m.entry[0][2] = 0.0f;
			m.entry[1][0] = s;
			m.entry[1][1] = c;
			m.entry[1][2] = 0.0f;
			m.entry[2][0] = 0.0f;
			m.entry[2][1] = 0.0f;
			m.entry[2][2] = 1.0f;
			return m;
		}

		// where an object stands, from its base object's bounds (no 3D needed: a picked-up item has none any more)
		struct Shape
		{
			RE::NiPoint3 center;  // of its footprint, at its bottom
			float        width = 0.0f;   // along its own x, y and up
			float        depth = 0.0f;
			float        height = 0.0f;
		};

		// with its 3D: its bounds turned exactly as it stands (a book upright on a shelf, a tipped-over urn). The
		// footprint is the two box sides lying most flat; the height and bottom are the turned box's.
		bool ShapeFrom3D(RE::TESObjectREFR* a_ref, const RE::TESBoundObject* a_base, Shape& a_out)
		{
			const auto* obj = a_ref->Get3D();
			if (!obj || !a_base) {
				return false;
			}
			const auto&        b = a_base->boundData;
			const RE::NiPoint3 lo{ static_cast<float>(b.boundMin.x), static_cast<float>(b.boundMin.y), static_cast<float>(b.boundMin.z) };
			const RE::NiPoint3 hi{ static_cast<float>(b.boundMax.x), static_cast<float>(b.boundMax.y), static_cast<float>(b.boundMax.z) };
			if (hi.x - lo.x + hi.y - lo.y < 1.0f) {
				return false;
			}
			const auto& R = obj->world.rotate;
			const auto& T = obj->world.translate;
			const float S = obj->world.scale;
			auto        toWorld = [&](float a_x, float a_y, float a_z) {
				return RE::NiPoint3{ T.x + S * (R.entry[0][0] * a_x + R.entry[0][1] * a_y + R.entry[0][2] * a_z),
					T.y + S * (R.entry[1][0] * a_x + R.entry[1][1] * a_y + R.entry[1][2] * a_z),
					T.z + S * (R.entry[2][0] * a_x + R.entry[2][1] * a_y + R.entry[2][2] * a_z) };
			};
			constexpr float big = std::numeric_limits<float>::max();
			RE::NiPoint3    mn{ big, big, big }, mx{ -big, -big, -big };
			for (int i = 0; i < 8; ++i) {
				const auto c = toWorld(i & 1 ? hi.x : lo.x, i & 2 ? hi.y : lo.y, i & 4 ? hi.z : lo.z);
				mn = { std::min(mn.x, c.x), std::min(mn.y, c.y), std::min(mn.z, c.z) };
				mx = { std::max(mx.x, c.x), std::max(mx.y, c.y), std::max(mx.z, c.z) };
			}
			// each side of the box in the world: how long it lies across the floor, and how upright it stands
			struct Side
			{
				float across;
				float upright;
			};
			std::array<Side, 3> sides{};
			const float         len[3] = { hi.x - lo.x, hi.y - lo.y, hi.z - lo.z };
			for (int i = 0; i < 3; ++i) {
				const float x = R.entry[0][i], y = R.entry[1][i], z = R.entry[2][i];
				sides[i] = { std::sqrt(x * x + y * y) * len[i] * S, std::abs(z) };
			}
			std::ranges::sort(sides, {}, &Side::upright);
			a_out.width = sides[0].across;
			a_out.depth = sides[1].across;
			a_out.height = mx.z - mn.z;
			a_out.center = { 0.5f * (mn.x + mx.x), 0.5f * (mn.y + mx.y), mn.z };
			return true;
		}

		Shape ShapeOf(RE::TESObjectREFR* a_ref)
		{
			Shape       sh;
			const auto* base = a_ref->GetBaseObject();
			const float scale = a_ref->GetScale();
			const auto  pos = a_ref->GetPosition();
			if (ShapeFrom3D(a_ref, base, sh)) {
				return sh;
			}
			if (base) {
				const auto& b = base->boundData;
				sh.width = std::abs(static_cast<float>(b.boundMax.x - b.boundMin.x)) * scale;
				sh.depth = std::abs(static_cast<float>(b.boundMax.y - b.boundMin.y)) * scale;
				sh.height = std::abs(static_cast<float>(b.boundMax.z - b.boundMin.z)) * scale;
				const float cx = 0.5f * static_cast<float>(b.boundMax.x + b.boundMin.x) * scale;
				const float cy = 0.5f * static_cast<float>(b.boundMax.y + b.boundMin.y) * scale;
				const float yaw = a_ref->GetAngleZ();
				// the game turns objects clockwise (seen from above) by their Z angle
				sh.center = { pos.x + cx * std::cos(yaw) + cy * std::sin(yaw), pos.y - cx * std::sin(yaw) + cy * std::cos(yaw),
					pos.z + static_cast<float>(b.boundMin.z) * scale };
			}
			if (sh.width + sh.depth < 1.0f) {
				// no bounds: its 3D's, if it has any
				if (const auto* obj = a_ref->Get3D(); obj && obj->worldBound.radius > 1.0f) {
					const float r = obj->worldBound.radius;
					sh.width = sh.depth = sh.height = r * 1.4f;
					sh.center = obj->worldBound.center;
					sh.center.z -= r * 0.7f;
				} else {
					sh.width = sh.depth = sh.height = 30.0f;
					sh.center = pos;
				}
			}
			return sh;
		}

		void Spawn(RE::TESObjectCELL* a_cell, RE::TESWorldSpace* a_world, Size a_size, const RE::NiPoint3& a_pos, float a_scale, float a_spread,
			int a_count)
		{
			const auto& s = Settings::Get();
			const auto& model = g_model[static_cast<int>(a_size)];
			auto*       explosion = g_explosion[static_cast<int>(a_size)];
			auto*       dh = RE::TESDataHandler::GetSingleton();
			if (!a_cell || (model.empty() && !explosion)) {
				return;
			}
			for (int i = 0; i < a_count; ++i) {
				RE::NiPoint3 p = a_pos;
				float        sc = a_scale;
				if (i > 0) {  // the extra layers a little off each other, so they read as one thicker cloud
					p.x += Rand(-a_spread, a_spread);
					p.y += Rand(-a_spread, a_spread);
					sc *= Rand(0.85f, 1.1f);
				}
				if (explosion && dh) {
					// placed exactly where the dust goes, as PlaceAtMe places one, then sized to the object
					const RE::NiPoint3 angle{ 0.0f, 0.0f, Rand(0.0f, 6.2832f) };
					const auto handle = dh->CreateReferenceAtLocation(explosion, p, angle, a_cell, a_world, nullptr, nullptr, RE::ObjectRefHandle(), false, true);
					auto       ref = handle.get();
					if (!ref) {
						SKSE::log::warn("Puff: the game wouldn't place {:08X}", explosion->GetFormID());
						continue;
					}
					if (std::abs(sc - 1.0f) > 0.02f) {
						ref->SetScale(sc);
					}
					if (i == 0 && g_probed < 4) {
						++g_probed;
						g_probes.push_back({ nullptr, handle, std::format("dust explosion {:08X}", explosion->GetFormID()), 1.0f });
					}
					continue;
				}
				auto* fx = RE::BSTempEffectParticle::Spawn(a_cell, s.lifetime, model.c_str(), Yaw(Rand(0.0f, 6.2832f)), p, sc, 7, nullptr);
				if (!fx) {
					SKSE::log::warn("Puff: the game wouldn't make the effect for {}", model);
				} else if (i == 0 && g_probed < 4) {
					++g_probed;
					g_probes.push_back({ RE::NiPointer<RE::BSTempEffectParticle>(fx), RE::ObjectRefHandle(), model, 1.0f });
				}
			}
		}

		void Sound(Snd a_which, const RE::NiPoint3& a_pos, float a_volume, float a_cutAfter = 0.0f)
		{
			const auto& s = Settings::Get();
			auto*       audio = RE::BSAudioManager::GetSingleton();
			if (!s.sound || !audio || a_volume <= 0.0f) {
				return;
			}
			const int         i = static_cast<int>(a_which);
			RE::BSSoundHandle h;
			if (g_sound[i]) {
				if (!audio->GetSoundHandle(h, g_sound[i])) {
					return;
				}
			} else {
				RE::BSResource::ID id;
				id.GenerateFromPath(kSoundFile[i]);
				audio->GetSoundHandleByFile(h, id, 0x1A, 128);
			}
			if (!h.IsValid()) {
				return;
			}
			h.SetPosition(a_pos);
			h.SetVolume(std::min(a_volume, 1.0f));
			h.Play();
			if (a_cutAfter > 0.0f) {
				g_fades.push_back({ h, a_cutAfter });
			}
		}

		// what each kind of disturbance sounds like
		void Sounds(Kind a_kind, const RE::NiPoint3& a_pos, float a_volume)
		{
			switch (a_kind) {
			case Kind::kItem:
				Sound(Snd::kRush, a_pos, a_volume, kRushLength);
				break;
			case Kind::kContainer:
				Sound(Snd::kWhump, a_pos, a_volume);
				Sound(Snd::kTrickle, a_pos, a_volume);
				break;
			case Kind::kSeat:
				Sound(Snd::kWhump, a_pos, a_volume * 0.8f);
				Sound(Snd::kTrickle, a_pos, a_volume * 0.8f);
				break;
			default:
				Sound(Snd::kWhump, a_pos, a_volume * 0.7f);
				Sound(Snd::kTrickle, a_pos, a_volume * 0.7f);
				break;
			}
		}

		void FindSounds()
		{
			auto* dh = RE::TESDataHandler::GetSingleton();
			int   found = 0;
			for (int i = 0; i < kSnds && dh; ++i) {
				g_sound[i] = dh->LookupForm<RE::BGSSoundDescriptorForm>(kSoundID[i], "Skyrim.esm");
				if (g_sound[i]) {
					++found;
					SKSE::log::info("Sound ({}): the game's {:08X}", kSoundName[i], g_sound[i]->GetFormID());
				} else {
					SKSE::log::warn("Sound ({}): Skyrim.esm's {:06X} is missing; its file plays straight from the archive", kSoundName[i], kSoundID[i]);
				}
			}
			g_soundNote = found == kSnds ? "the game's own dust sounds (a whump, a trickle, a rush)" :
			                               std::format("{} of the game's 3 dust sounds found, the rest played from their files", found);
		}

		void MakeMeshes()
		{
			std::error_code ec;
			std::filesystem::create_directories(std::filesystem::path("Data") / kOutFolder, ec);
			for (int i = 0; i < kSizes; ++i) {
				const std::string src = std::format("meshes\\effects\\fxdustburst{}.nif", kSuffix[i]);
				const std::string name = std::format("dustpuff_{}.nif", kSuffix[i]);
				g_model[i] = std::format("effects\\fxdustburst{}.nif", kSuffix[i]);  // fallback: the game's own

				const auto in = ReadGameFile(src);
				if (in.empty()) {
					SKSE::log::error("{}: not found in the game's archives", src);
					continue;
				}
				const auto r = NifPatch::SelfRunning(in);
				if (!r.ok) {
					SKSE::log::error("{}: couldn't be made to run on its own ({}); using it as it is, which may not show", src, r.error);
					continue;
				}
				const auto disk = std::filesystem::path("Data") / kOutFolder / name;
				if (ReadDisk(disk) != r.bytes) {
					std::ofstream o(disk, std::ios::binary | std::ios::trunc);
					o.write(reinterpret_cast<const char*>(r.bytes.data()), static_cast<std::streamsize>(r.bytes.size()));
					o.close();
					if (!o) {
						SKSE::log::error("Couldn't write {}; using {} as it is, which may not show", disk.string(), src);
						continue;
					}
					SKSE::log::info("Made {} from {} ({} controllers rewired, {} emitter pulses widened)", disk.string(), src, r.controllers, r.widened);
				}
				g_model[i] = std::format("Hearthdust\\{}", name);
				g_made[i] = true;
			}
		}
	}

	void Prepare()
	{
		MakeMeshes();
		FindSounds();
		auto* dh = RE::TESDataHandler::GetSingleton();
		for (int i = 0; i < kSizes && dh; ++i) {
			auto* e = dh->LookupForm<RE::BGSExplosion>(kExplosionID[i], "Skyrim.esm");
			const char* model = e ? e->GetModel() : nullptr;
			if (!e || !model || Settings::Lower(model).find("fxdustburst") == std::string::npos) {
				SKSE::log::warn("Skyrim.esm's dust explosion {:06X} isn't the dust burst it should be: the {} puff uses the patched copy",
					kExplosionID[i], kSuffix[i]);
				continue;
			}
			g_explosion[i] = e;
			SKSE::log::info("Puffs ({}): the game's dust explosion {:08X} ({})", kSuffix[i], e->GetFormID(), model);
		}
	}

	const char* Name(Kind a_kind)
	{
		switch (a_kind) {
		case Kind::kSeat:
			return "sat on";
		case Kind::kStation:
			return "used";
		case Kind::kContainer:
			return "opened";
		default:
			return "taken";
		}
	}

	Plan PlanFor(RE::TESObjectREFR* a_ref, Kind a_kind, RE::Actor* a_by)
	{
		Plan plan;
		if (!a_ref) {
			return plan;
		}
		auto* cell = a_ref->GetParentCell();
		if (!cell) {
			// an item already lifted out of the world as it's picked up: it was within your reach
			auto* pc = RE::PlayerCharacter::GetSingleton();
			cell = pc ? pc->GetParentCell() : nullptr;
		}
		if (!cell) {
			return plan;
		}
		const auto& s = Settings::Get();
		const Shape sh = ShapeOf(a_ref);
		const float span = std::max(8.0f, 0.5f * (sh.width + sh.depth));
		const float longest = std::max(sh.width, sh.depth);

		RE::NiPoint3 pos = sh.center;
		Size         size = Size::kSmall;
		float        scale = span / kRingWidth;
		float        loud = 1.0f;
		switch (a_kind) {
		case Kind::kSeat:
			{
				// from under whoever sat down: their pelvis, a hand's width lower, is the seat
				RE::NiAVObject* pelvis = nullptr;
				if (auto* root = a_by ? a_by->Get3D() : nullptr) {
					pelvis = root->GetObjectByName("NPC Pelvis [Pelv]");
				}
				if (pelvis) {
					pos = pelvis->world.translate;
					pos.z -= 12.0f;
				} else {
					pos.z += sh.height * 0.45f;
				}
				size = longest < 90.0f ? Size::kSmall : Size::kMedium;
				pos.z += kRingDepth * std::clamp(scale * s.size, 0.25f, 4.0f);
				break;
			}
		case Kind::kStation:
			pos.z += sh.height;
			size = longest < 90.0f ? Size::kSmall : Size::kMedium;
			pos.z += kRingDepth * std::clamp(scale * s.size, 0.25f, 4.0f);
			break;
		case Kind::kContainer:
			pos.z += std::max(0.0f, sh.height - 4.0f);
			size = longest < 40.0f ? Size::kTiny : longest < 80.0f ? Size::kSmall : Size::kMedium;
			loud = longest < 40.0f ? 0.7f : 1.0f;
			break;
		case Kind::kItem:
			size = Size::kTiny;
			scale = span / 40.0f;  // the tiny burst, a little tighter: a book's puff, not a chest's
			loud = 0.8f;
			// at once, from where it lay: an item's one puff
			plan.quick = true;
			plan.quickPos = { pos.x, pos.y, pos.z + 1.0f };
			plan.quickScale = std::clamp(span / 28.0f * s.size, 0.4f, 1.6f);
			// (the haze stands in only should the quick puff be refused: its ring on the shelf)
			pos.z += kRingDepth * std::clamp(scale * s.size, 0.25f, 4.0f);
			break;
		}
		plan.cell = cell;
		plan.world = cell->IsInteriorCell() ? nullptr : a_ref->GetWorldspace();
		plan.pos = pos;
		plan.size = size;
		plan.scale = std::clamp(scale * s.size, 0.25f, 4.0f);
		plan.spread = span * 0.15f;
		plan.loud = loud;
		plan.kind = a_kind;
		plan.id = a_ref->GetFormID();
		const char* name = a_ref->GetDisplayFullName();
		plan.what = name && *name ? name : (a_ref->GetBaseObject() ? a_ref->GetBaseObject()->GetName() : "");
		plan.shape = std::format("{}x{}x{}", static_cast<int>(sh.width), static_cast<int>(sh.depth), static_cast<int>(sh.height));
		return plan;
	}

	void Play(const Plan& a_plan)
	{
		if (!a_plan.cell) {
			return;
		}
		const auto& s = Settings::Get();
		// one puff per object: an item gets only its quick puff (the haze is the stand-in should the game refuse it)
		bool done = false;
		if (a_plan.quick) {
			// lifetime 0: the impact runs its own length, as it does off an arrow
			auto* fx = RE::BSTempEffectParticle::Spawn(a_plan.cell, 0.0f, kQuickPuff, Yaw(Rand(0.0f, 6.2832f)), a_plan.quickPos, a_plan.quickScale, 7, nullptr);
			if (fx) {
				done = true;
				if (g_probed < 6) {
					++g_probed;
					g_probes.push_back({ RE::NiPointer<RE::BSTempEffectParticle>(fx), RE::ObjectRefHandle(), "an item's quick puff", 1.0f });
				}
			}
		}
		if (!done) {
			Spawn(a_plan.cell, a_plan.world, a_plan.size, a_plan.pos, a_plan.scale, a_plan.spread, s.thickness);
		}
		Sounds(a_plan.kind, a_plan.pos, s.volume * a_plan.loud);
		if (s.debugLog) {
			SKSE::log::info("Puff: {} ({:08X}) {} | {} burst x{:.2f}, {} units", a_plan.what, a_plan.id, Name(a_plan.kind),
				kSuffix[static_cast<int>(a_plan.size)], a_plan.scale, a_plan.shape);
		}
	}

	void Puff(RE::TESObjectREFR* a_ref, Kind a_kind, RE::Actor* a_by)
	{
		Play(PlanFor(a_ref, a_kind, a_by));
	}

	void PuffLater(RE::TESObjectREFR* a_ref, Kind a_kind, RE::Actor* a_by, float a_delay)
	{
		if (!a_ref) {
			return;
		}
		if (a_delay <= 0.0f) {
			Puff(a_ref, a_kind, a_by);
			return;
		}
		g_pending.push_back({ a_ref->GetHandle(), a_by ? a_by->GetHandle() : RE::ActorHandle{}, a_kind, a_delay });
	}

	void Update(float a_delta)
	{
		for (auto it = g_fades.begin(); it != g_fades.end();) {
			it->left -= a_delta;
			if (it->left > 0.0f) {
				++it;
				continue;
			}
			if (it->handle.IsValid()) {
				it->handle.FadeOutAndRelease(600);
			}
			it = g_fades.erase(it);
		}
		for (auto it = g_probes.begin(); it != g_probes.end();) {
			it->left -= a_delta;
			if (it->left > 0.0f) {
				++it;
				continue;
			}
			RE::NiPointer<RE::TESObjectREFR> placed = it->ref.get();
			auto* obj = it->fx ? it->fx->particleObject.get() : placed ? placed->Get3D() : nullptr;
			if (!obj) {
				SKSE::log::warn("Puff check: {} hasn't loaded a second on (nothing to show)", it->model);
			} else {
				int        systems = 0;
				const auto alive = CountParticles(obj, systems);
				SKSE::log::info("Puff check: {} loaded, {} particle systems, {} dust particles in the air", it->model, systems, alive);
			}
			it = g_probes.erase(it);
		}
		if (g_pending.empty()) {
			return;
		}
		std::vector<Pending> due;
		for (auto it = g_pending.begin(); it != g_pending.end();) {
			it->left -= a_delta;
			if (it->left <= 0.0f) {
				due.push_back(*it);
				it = g_pending.erase(it);
			} else {
				++it;
			}
		}
		for (auto& p : due) {
			auto ref = p.ref.get();
			auto by = p.by.get();
			if (ref && ref->Is3DLoaded()) {
				Puff(ref.get(), p.kind, by.get());
			}
		}
	}

	void TestPuff(Size a_size)
	{
		auto* pc = RE::PlayerCharacter::GetSingleton();
		auto* cell = pc ? pc->GetParentCell() : nullptr;
		if (!cell) {
			return;
		}
		const float  heading = pc->GetAngleZ();
		RE::NiPoint3 pos = pc->GetPosition();
		pos.x += std::sin(heading) * 150.0f;
		pos.y += std::cos(heading) * 150.0f;
		const auto& s = Settings::Get();
		Spawn(cell, cell->IsInteriorCell() ? nullptr : pc->GetWorldspace(), a_size, pos, std::clamp(s.size, 0.25f, 4.0f), 8.0f, s.thickness);
		Sounds(Kind::kContainer, pos, s.volume);
	}

	std::string Status()
	{
		const int explosions = static_cast<int>(std::ranges::count_if(g_explosion, [](auto* e) { return e != nullptr; }));
		if (explosions == kSizes) {
			return "Puffs: the game's own dust-trap explosions.\nSound: " + g_soundNote + ".";
		}
		const int made = static_cast<int>(std::ranges::count(g_made, true));
		std::string meshes = made == kSizes ? "Dust meshes made from the game's own." :
		                     made == 0      ? "Dust meshes couldn't be made: using the game's own as they are (they may not show). See Hearthdust.log." :
		                                      "Some dust meshes couldn't be made: see Hearthdust.log.";
		return meshes + "\nSound: " + g_soundNote + ".";
	}
}
