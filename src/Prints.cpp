// Hearthdust - old places puff dust the first time you disturb them.
// Copyright (C) 2026 evodube. GPL-3.0 (LICENSE.txt).
#include "Prints.h"

#include "Places.h"
#include "Settings.h"

namespace Prints
{
	namespace
	{
		// the helper node each print is cast down from: under the foot, turned to the walker's heading
		constexpr const char* kNode = "HearthdustPrint";

		constexpr std::array<const char*, 2> kDiffuse = { "Hearthdust\\print_l.dds", "Hearthdust\\print_r.dds" };
		constexpr std::array<const char*, 2> kNormal = { "Hearthdust\\print_l_n.dds", "Hearthdust\\print_r_n.dds" };
		constexpr std::array<const char*, 2> kFootNode = { "NPC L Foot [Lft ]", "NPC R Foot [Rft ]" };

		// the impact's own effect: nothing (an empty node), or with step dust the game's arrow-in-dust puff
		constexpr const char* kNoModel = "Effects\\FXEmptyObject.nif";
		constexpr const char* kStepDust = "Effects\\ImpactEffects\\ImpactArrowDust01.nif";

		// the decal's size in game units: a boot sole about 20 long (28 cm) with the texture's margin round it
		constexpr float kWidth = 11.5f;
		constexpr float kHeight = 23.0f;

		// the print's tint over the white texture: dust scuffed up (light), or dust pressed away (dark)
		const std::array<RE::Color, 2> kLook = { RE::Color(214, 200, 176, 255), RE::Color(46, 41, 34, 255) };

		struct Foot
		{
			RE::BGSTextureSet*    tex = nullptr;
			RE::BGSImpactData*    impact = nullptr;
			RE::BGSImpactDataSet* set = nullptr;
		};
		std::array<Foot, 2> g_feet{};  // left, right
		std::string         g_note = "not made yet";
		std::size_t         g_materials = 0;

		struct Step
		{
			RE::ActorHandle actor;
			int             foot;  // 0 left, 1 right
			bool            test;  // the menu's: anywhere, no checks
		};
		std::mutex        g_lock;
		std::vector<Step> g_queue;

		std::unordered_map<std::uint64_t, RE::NiPoint3> g_last;  // where each actor's each foot last printed
		float                                           g_clock = 0.0f;
		std::atomic<int>                                g_alive = 0;

		template <class T>
		T* Make()
		{
			auto* factory = RE::IFormFactory::GetConcreteFormFactoryByType<T>();
			return factory ? factory->Create() : nullptr;
		}

		// the game turns objects clockwise (seen from above) by their Z angle: local +Y points along the heading
		RE::NiMatrix3 Heading(float a_angle)
		{
			RE::NiMatrix3 m;
			const float   c = std::cos(a_angle), s = std::sin(a_angle);
			m.entry[0][0] = c;
			m.entry[0][1] = s;
			m.entry[0][2] = 0.0f;
			m.entry[1][0] = -s;
			m.entry[1][1] = c;
			m.entry[1][2] = 0.0f;
			m.entry[2][0] = 0.0f;
			m.entry[2][1] = 0.0f;
			m.entry[2][2] = 1.0f;
			return m;
		}

		// a_t transposed times a_m (the inverse of a rotation, applied)
		RE::NiMatrix3 TMul(const RE::NiMatrix3& a_t, const RE::NiMatrix3& a_m)
		{
			RE::NiMatrix3 out;
			for (int r = 0; r < 3; ++r) {
				for (int c = 0; c < 3; ++c) {
					out.entry[r][c] = a_t.entry[0][r] * a_m.entry[0][c] + a_t.entry[1][r] * a_m.entry[1][c] + a_t.entry[2][r] * a_m.entry[2][c];
				}
			}
			return out;
		}

		RE::NiPoint3 TMul(const RE::NiMatrix3& a_t, const RE::NiPoint3& a_p)
		{
			return { a_t.entry[0][0] * a_p.x + a_t.entry[1][0] * a_p.y + a_t.entry[2][0] * a_p.z,
				a_t.entry[0][1] * a_p.x + a_t.entry[1][1] * a_p.y + a_t.entry[2][1] * a_p.z,
				a_t.entry[0][2] * a_p.x + a_t.entry[1][2] * a_p.y + a_t.entry[2][2] * a_p.z };
		}

		// the helper node on this actor's 3D (made the first time, and again after the 3D is rebuilt)
		RE::NiNode* HelperOn(RE::NiNode* a_root)
		{
			if (auto* found = a_root->GetObjectByName(kNode)) {
				return found->AsNode();
			}
			auto* node = RE::NiNode::Create(0);
			if (!node) {
				return nullptr;
			}
			node->name = kNode;
			a_root->AttachChild(node, true);
			return node;
		}

		// whether this actor's steps leave prints, by the INI's [Footprints]
		bool Prints(RE::Actor* a_actor)
		{
			const auto& s = Settings::Get();
			if (a_actor->IsPlayerRef()) {
				return s.printsPlayer;
			}
			return s.printsFollowers && a_actor->IsPlayerTeammate();
		}

		void Lay(const Step& a_step)
		{
			const auto& s = Settings::Get();
			auto        actor = a_step.actor.get();
			if (!actor || !g_feet[0].set) {
				return;
			}
			if (!a_step.test) {
				if (!s.enabled || !s.prints || !Prints(actor.get()) || actor->IsOnMount()) {
					return;
				}
				if (!Places::Check(actor.get()).dusty) {
					return;
				}
			}
			// the feet are on the third-person skeleton, even when you're looking through your own eyes
			auto* third = actor->Get3D(false);
			auto* root = third ? third->AsNode() : nullptr;
			auto* foot = root ? root->GetObjectByName(kFootNode[a_step.foot]) : nullptr;
			if (!foot) {
				return;  // not loaded, or a creature without these feet
			}
			// never in water: wading through a stream, or a pool over the floor under the foot
			if (!a_step.test) {
				if (actor->IsInWater()) {
					return;
				}
				if (auto* tes = RE::TES::GetSingleton()) {
					const float water = tes->GetWaterHeight(foot->world.translate, actor->GetParentCell());
					if (foot->world.translate.z < water + 4.0f) {
						return;
					}
				}
			}

			// the middle of the sole: a little ahead of the ankle bone, the way the actor faces
			const float        heading = actor->GetAngleZ();
			const float        scale = actor->GetScale();
			const RE::NiPoint3 forward{ std::sin(heading), std::cos(heading), 0.0f };
			RE::NiPoint3       at = foot->world.translate + forward * (5.0f * scale);

			// turning on the spot lands steps in the same place: one print there is enough
			const std::uint64_t key = (static_cast<std::uint64_t>(actor->GetFormID()) << 1) | static_cast<std::uint64_t>(a_step.foot);
			if (!a_step.test) {
				if (const auto it = g_last.find(key); it != g_last.end() && it->second.GetDistance(at) < 6.0f * scale) {
					return;
				}
			}
			g_last[key] = at;

			// cast from a little above the sole, straight down onto the floor. The decal lies along the node's
			// backward axis, so it's turned half round from the heading (then by the INI's Turn, should it need it).
			at.z += 18.0f;
			const auto turned = Heading(heading + 3.14159265f + static_cast<float>(s.printTurn) * 0.0174533f);
			// the helper goes on both of your skeletons: the impact looks it up on whichever one is showing
			auto* firstPerson = actor->IsPlayerRef() && actor->Get3D(true) ? actor->Get3D(true)->AsNode() : nullptr;
			bool  placed = false;
			for (auto* r : { root, firstPerson }) {
				if (!r || (r == firstPerson && r == root)) {
					continue;
				}
				auto* node = HelperOn(r);
				if (!node) {
					continue;
				}
				const auto& parent = r->world;
				node->local.rotate = TMul(parent.rotate, turned);
				node->local.translate = TMul(parent.rotate, at - parent.translate) / std::max(parent.scale, 0.01f);
				node->local.scale = 1.0f / std::max(parent.scale, 0.01f);
				node->world.rotate = turned;
				node->world.translate = at;
				node->world.scale = 1.0f;
				placed = true;
			}
			if (!placed) {
				return;
			}

			const int    tex = s.swapFeet ? 1 - a_step.foot : a_step.foot;
			RE::NiPoint3 down{ 0.0f, 0.0f, -1.0f };
			auto*        impacts = RE::BGSImpactManager::GetSingleton();
			if (impacts) {
				const bool played = impacts->PlayImpactEffect(actor.get(), g_feet[tex].set, kNode, down, 60.0f, true, false);
				static int logged = 0;
				if (logged < 3 || (!played && logged < 6)) {
					++logged;
					SKSE::log::info("Footprint ({}, {} foot): {}", actor->GetDisplayFullName(), a_step.foot == 0 ? "left" : "right",
						played ? "laid" : "the impact didn't play (nothing under the foot within reach?)");
				}
			}
		}

		// the game gives a decal the Skyrim.ini's fDecalLifetime (30 s by default); prints get the INI's Seconds
		void Keep()
		{
			auto* mgr = RE::BGSDecalManager::GetSingleton();
			if (!mgr) {
				return;
			}
			const float                         want = Settings::Get().printSeconds;
			std::unordered_set<RE::BSTempEffect*> seen;
			auto keep = [&](RE::BSTempEffect* a_effect, const RE::BGSTextureSet* a_tex) {
				if (!a_effect || !a_tex || (a_tex != g_feet[0].tex && a_tex != g_feet[1].tex)) {
					return;
				}
				seen.insert(a_effect);
				if (want > 0.0f && a_effect->lifetime < want) {
					a_effect->lifetime = want;
				}
			};
			for (auto& e : mgr->decals) {
				if (!e) {
					continue;
				}
				if (e->GetType() == RE::TEMP_EFFECT_TYPE::kDecal) {
					keep(e.get(), static_cast<RE::BSTempEffectSimpleDecal*>(e.get())->textureSet);
				} else if (e->GetType() == RE::TEMP_EFFECT_TYPE::kGeometryDecal) {
					keep(e.get(), static_cast<RE::BSTempEffectGeometryDecal*>(e.get())->texSet);
				}
			}
			for (auto& e : mgr->simpleDecals) {
				if (e) {
					keep(e.get(), e->textureSet);
				}
			}
			g_alive = static_cast<int>(seen.size());
		}

		struct Steps : RE::BSTEventSink<RE::BGSFootstepEvent>
		{
			// footsteps come from the animation update, which can run off the main thread: only queue them here
			RE::BSEventNotifyControl ProcessEvent(const RE::BGSFootstepEvent* a_event, RE::BSTEventSource<RE::BGSFootstepEvent>*) override
			{
				const auto& s = Settings::Get();
				if (!a_event || !s.enabled || !s.prints) {
					return RE::BSEventNotifyControl::kContinue;
				}
				const std::string_view tag = a_event->tag.c_str() ? a_event->tag.c_str() : "";
				// FootLeft, FootSprintLeft...; a scuff (a foot dragged round while turning) leaves no print
				if (tag.find("Scuff") != std::string_view::npos) {
					return RE::BSEventNotifyControl::kContinue;
				}
				const bool left = tag.find("Left") != std::string_view::npos;
				const bool right = tag.find("Right") != std::string_view::npos;
				if (left == right) {
					return RE::BSEventNotifyControl::kContinue;
				}
				std::scoped_lock l(g_lock);
				if (g_queue.size() < 64) {
					g_queue.push_back({ a_event->actor, left ? 0 : 1, false });
				}
				return RE::BSEventNotifyControl::kContinue;
			}
		};
		Steps g_steps;
	}

	void Apply()
	{
		const auto& s = Settings::Get();
		for (auto& f : g_feet) {
			if (!f.impact) {
				continue;
			}
			auto& d = f.impact->dData.data;
			d.decalMinWidth = d.decalMaxWidth = kWidth * s.printSize;
			d.decalMinHeight = d.decalMaxHeight = kHeight * s.printSize;
			d.color = kLook[static_cast<std::size_t>(std::clamp(s.printLook, 0, 1))];
			f.impact->SetModel(s.stepDust ? kStepDust : kNoModel);
		}
	}

	void Init()
	{
		auto* dh = RE::TESDataHandler::GetSingleton();
		if (!dh) {
			return;
		}
		for (int i = 0; i < 2; ++i) {
			auto& f = g_feet[i];
			f.tex = Make<RE::BGSTextureSet>();
			f.impact = Make<RE::BGSImpactData>();
			f.set = Make<RE::BGSImpactDataSet>();
			if (!f.tex || !f.impact || !f.set) {
				g_feet = {};
				g_note = "the print forms couldn't be made: no footprints";
				SKSE::log::error("Footprints: {}", g_note);
				return;
			}
			f.tex->SetTexturePath(RE::BSTextureSet::Texture::kDiffuse, kDiffuse[i]);
			f.tex->SetTexturePath(RE::BSTextureSet::Texture::kNormal, kNormal[i]);

			auto& d = f.impact->data;
			d.effectDuration = 1.0f;
			d.orient = RE::BGSImpactData::ORIENTATION::kSurfaceNormal;
			d.angleThreshold = 60.0f;  // floors and stairs; never up a wall
			d.placementRadius = 0.0f;  // exactly under the foot
			d.soundLevel = RE::SOUND_LEVEL::kSilent;
			d.flags = RE::BGSImpactData::IMPACT_DATA_DATA::Flag::kNone;  // it has decal data
			d.resultOverride = RE::ImpactResult::kNone;
			f.impact->decalTextureSet = f.tex;
			f.impact->decalTextureSet2 = nullptr;
			f.impact->sound1 = nullptr;
			f.impact->sound2 = nullptr;
			f.impact->hazard = nullptr;
			auto& dd = f.impact->dData.data;
			dd.depth = 16.0f;
			dd.shininess = 0.0f;
			dd.parallaxScale = 0.0f;
			dd.parallaxPasses = 0;
			// soft edges, and the whole texture is one print (not a 2x2 sheet the game picks a quarter of)
			dd.flags = static_cast<RE::DECAL_DATA_DATA::Flag>(RE::DECAL_DATA_DATA::kAlphaBlending | RE::DECAL_DATA_DATA::kNoSubtextures);

			// every floor the step can land on, but water
			std::size_t n = 0;
			for (auto* m : dh->GetFormArray<RE::BGSMaterialType>()) {
				const char* name = m ? m->materialName.c_str() : nullptr;
				if (!m || (name && Settings::Lower(name).find("water") != std::string::npos)) {
					continue;
				}
				f.set->impactMap.insert({ m, f.impact });
				++n;
			}
			g_materials = n;
		}
		Apply();

		auto* steps = RE::BGSFootstepManager::GetSingleton();
		if (!steps) {
			g_note = "couldn't listen for footsteps: no footprints";
			SKSE::log::error("Footprints: {}", g_note);
			return;
		}
		static_cast<RE::BSTEventSource<RE::BGSFootstepEvent>*>(steps)->AddEventSink(&g_steps);
		g_note = std::format("print decals made, on {} floor materials", g_materials);
		SKSE::log::info("Footprints: {}", g_note);
	}

	void Update(float a_delta)
	{
		std::vector<Step> steps;
		{
			std::scoped_lock l(g_lock);
			steps.swap(g_queue);
		}
		for (const auto& step : steps) {
			Lay(step);
		}
		g_clock += a_delta;
		if (g_clock >= 0.5f) {
			g_clock = 0.0f;
			Keep();
			if (g_last.size() > 256) {
				g_last.clear();
			}
		}
	}

	void Test()
	{
		auto* pc = RE::PlayerCharacter::GetSingleton();
		if (!pc) {
			return;
		}
		std::scoped_lock l(g_lock);
		g_queue.push_back({ pc->GetHandle(), 0, true });
		g_queue.push_back({ pc->GetHandle(), 1, true });
	}

	std::string Status()
	{
		return std::format("Footprints: {}; {} on the ground.", g_note, g_alive.load());
	}
}
