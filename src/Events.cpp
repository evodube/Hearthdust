// Hearthdust - old places puff dust the first time you disturb them.
// Copyright (C) 2026 evodube. GPL-3.0 (LICENSE.txt).
#include "Events.h"

#include "Dust.h"
#include "Places.h"
#include "Settings.h"
#include "Touched.h"

namespace Events
{
	namespace
	{
		using Kind = Dust::Kind;
		using Control = RE::BSEventNotifyControl;

		// made while playing (dropped items, things other mods place): never old, never dusty
		bool Dynamic(const RE::TESObjectREFR* a_ref) { return (a_ref->GetFormID() >> 24) == 0xFF; }

		// whether this actor's sitting down disturbs the dust, by the INI's [General]
		bool Counts(RE::Actor* a_actor)
		{
			const auto& s = Settings::Get();
			if (!a_actor) {
				return false;
			}
			if (a_actor->IsPlayerRef()) {
				return s.player;
			}
			return a_actor->IsPlayerTeammate() ? s.followers : s.others;
		}

		// things that lie out and get picked up (or read) when activated
		bool PickUp(RE::FormType a_type)
		{
			switch (a_type) {
			case RE::FormType::Book:
			case RE::FormType::Misc:
			case RE::FormType::Armor:
			case RE::FormType::Weapon:
			case RE::FormType::AlchemyItem:
			case RE::FormType::Ingredient:
			case RE::FormType::Scroll:
			case RE::FormType::SoulGem:
			case RE::FormType::KeyMaster:
			case RE::FormType::Ammo:
				return true;
			default:
				return false;
			}
		}

		// something you dropped yourself, lying where you left it
		bool DroppedByPlayer(RE::TESObjectREFR* a_ref)
		{
			auto* pc = RE::PlayerCharacter::GetSingleton();
			auto* list = pc ? pc->extraList.GetByType<RE::ExtraDroppedItemList>() : nullptr;
			if (!list) {
				return false;
			}
			const auto h = a_ref->GetHandle();
			return std::ranges::any_of(list->droppedItemList, [&](const RE::ObjectRefHandle& a_h) { return a_h == h; });
		}

		const char* NameOf(RE::TESObjectREFR* a_ref)
		{
			const char* n = a_ref->GetDisplayFullName();
			if (n && *n) {
				return n;
			}
			const auto* base = a_ref->GetBaseObject();
			return base ? base->GetName() : "";
		}

		// is it dusty here, and is this the first time (or has the dust settled back)? Marks it disturbed if so.
		bool FirstTouch(RE::TESObjectREFR* a_ref, Kind a_kind)
		{
			const auto& s = Settings::Get();
			const auto  v = Places::Check(a_ref);
			if (!v.dusty) {
				if (s.debugLog) {
					SKSE::log::info("{} ({:08X}) {}: not dusty here | {}", NameOf(a_ref), a_ref->GetFormID(), Dust::Name(a_kind), v.why);
				}
				return false;
			}
			const float since = Touched::DaysSince(a_ref->GetFormID());
			if (!Touched::Disturb(a_ref)) {
				if (s.debugLog) {
					SKSE::log::info("{} ({:08X}) {}: still settling, disturbed {:.1f} days ago", NameOf(a_ref), a_ref->GetFormID(), Dust::Name(a_kind), since);
				}
				return false;
			}
			// not everything old is thick with dust: one roll per object, and a miss counts as disturbed all the same,
			// so it can't be tried again until its dust would have settled back
			thread_local std::mt19937 rng{ std::random_device{}() };
			if (std::uniform_real_distribution<float>(0.0f, 100.0f)(rng) >= s.chance) {
				if (s.debugLog) {
					SKSE::log::info("{} ({:08X}) {}: disturbed, but no dust on this one ({:.0f}% chance) | {}", NameOf(a_ref), a_ref->GetFormID(),
						Dust::Name(a_kind), s.chance, v.why);
				}
				return false;
			}
			if (s.debugLog) {
				SKSE::log::info("{} ({:08X}) {}: disturbed | {}", NameOf(a_ref), a_ref->GetFormID(), Dust::Name(a_kind), v.why);
			}
			return true;
		}

		// main thread: a container that's been opened (or taken from)
		void Opened(RE::TESObjectREFR* a_ref)
		{
			const auto& s = Settings::Get();
			if (!s.enabled || !s.open || !s.player || !a_ref || Dynamic(a_ref) || a_ref->IsLocked()) {
				return;  // still locked: it puffs when it's picked and opens
			}
			const auto* base = a_ref->GetBaseObject();
			if (!base || base->GetFormType() != RE::FormType::Container) {
				return;  // a body, a pickpocketed NPC
			}
			if (FirstTouch(a_ref, Kind::kContainer)) {
				Dust::Puff(a_ref, Kind::kContainer, RE::PlayerCharacter::GetSingleton());
			}
		}

		// main thread: someone has sat or lain down, or started using a crafting station
		void Seated(RE::TESObjectREFR* a_who, RE::TESObjectREFR* a_furniture)
		{
			const auto& s = Settings::Get();
			auto*       actor = a_who ? a_who->As<RE::Actor>() : nullptr;
			if (!s.enabled || !actor || !a_furniture || !Counts(actor) || Dynamic(a_furniture)) {
				return;
			}
			auto* base = a_furniture->GetBaseObject();
			auto* furniture = base ? base->As<RE::TESFurniture>() : nullptr;
			if (!furniture) {
				return;
			}
			const bool station = furniture->workBenchData.benchType != RE::TESFurniture::WorkBenchData::BenchType::kNone;
			if (station ? !s.stations : !s.sit) {
				return;
			}
			// invisible furniture markers (leaning on a wall, sitting on the ground) have no seat to puff off
			const char* model = furniture->GetModel();
			if (!model || !*model || Settings::Lower(model).find("marker") != std::string::npos) {
				return;
			}
			const Kind kind = station ? Kind::kStation : Kind::kSeat;
			if (FirstTouch(a_furniture, kind)) {
				Dust::PuffLater(a_furniture, kind, actor, station ? 0.3f : s.sitDelay);
			}
		}

		struct Furniture : RE::BSTEventSink<RE::TESFurnitureEvent>
		{
			Control ProcessEvent(const RE::TESFurnitureEvent* a_event, RE::BSTEventSource<RE::TESFurnitureEvent>*) override
			{
				if (!a_event || a_event->type != RE::TESFurnitureEvent::FurnitureEventType::kEnter || !Settings::Get().enabled) {
					return Control::kContinue;
				}
				auto who = a_event->actor;
				auto furniture = a_event->targetFurniture;
				if (who && furniture) {
					SKSE::GetTaskInterface()->AddTask([who, furniture]() { Seated(who.get(), furniture.get()); });
				}
				return Control::kContinue;
			}
		};

		struct Activate : RE::BSTEventSink<RE::TESActivateEvent>
		{
			Control ProcessEvent(const RE::TESActivateEvent* a_event, RE::BSTEventSource<RE::TESActivateEvent>*) override
			{
				const auto& s = Settings::Get();
				if (!a_event || !s.enabled || !s.player || !a_event->actionRef || !a_event->actionRef->IsPlayerRef() || !a_event->objectActivated) {
					return Control::kContinue;
				}
				auto        obj = a_event->objectActivated;
				const auto* base = obj->GetBaseObject();
				if (!base) {
					return Control::kContinue;
				}
				const auto type = base->GetFormType();
				if (type == RE::FormType::Container) {
					if (s.open) {
						// once the activation is done: a key in your pack may have just unlocked it
						SKSE::GetTaskInterface()->AddTask([obj]() { Opened(obj.get()); });
					}
				} else if (s.take && PickUp(type) && !Dynamic(obj.get()) && !DroppedByPlayer(obj.get())) {
					// anything dropped is a new object the game makes there and then (yours, an NPC's, a script's): only
					// what was placed in the world from the start has had years to gather dust
					// measured now, while it's still on the shelf; played once it's been picked up
					if (FirstTouch(obj.get(), Kind::kItem)) {
						auto plan = Dust::PlanFor(obj.get(), Kind::kItem);
						SKSE::GetTaskInterface()->AddTask([plan]() { Dust::Play(plan); });
					}
				}
				return Control::kContinue;
			}
		};

		// a container's menu opening: covers one that's just been lockpicked, and ones opened by other means
		struct Menus : RE::BSTEventSink<RE::MenuOpenCloseEvent>
		{
			Control ProcessEvent(const RE::MenuOpenCloseEvent* a_event, RE::BSTEventSource<RE::MenuOpenCloseEvent>*) override
			{
				if (a_event && a_event->opening && a_event->menuName == RE::ContainerMenu::MENU_NAME && Settings::Get().enabled) {
					SKSE::GetTaskInterface()->AddTask([]() {
						const auto ref = RE::TESObjectREFR::LookupByHandle(RE::ContainerMenu::GetTargetRefHandle());
						Opened(ref.get());
					});
				}
				return Control::kContinue;
			}
		};

		// something taken out of a container straight into your pack (QuickLoot and the like never open its menu)
		struct Taken : RE::BSTEventSink<RE::TESContainerChangedEvent>
		{
			Control ProcessEvent(const RE::TESContainerChangedEvent* a_event, RE::BSTEventSource<RE::TESContainerChangedEvent>*) override
			{
				const auto& s = Settings::Get();
				if (!a_event || !s.enabled || !s.open || a_event->newContainer != 0x14 || a_event->oldContainer == 0 || a_event->oldContainer == 0x14) {
					return Control::kContinue;
				}
				const auto from = a_event->oldContainer;
				SKSE::GetTaskInterface()->AddTask([from]() { Opened(RE::TESForm::LookupByID<RE::TESObjectREFR>(from)); });
				return Control::kContinue;
			}
		};

		Furniture g_furniture;
		Activate  g_activate;
		Menus     g_menus;
		Taken     g_taken;
	}

	void Register()
	{
		auto* events = RE::ScriptEventSourceHolder::GetSingleton();
		auto* ui = RE::UI::GetSingleton();
		if (!events || !ui) {
			SKSE::log::error("Couldn't reach the game's events: nothing will puff");
			return;
		}
		events->AddEventSink<RE::TESFurnitureEvent>(&g_furniture);
		events->AddEventSink<RE::TESActivateEvent>(&g_activate);
		events->AddEventSink<RE::TESContainerChangedEvent>(&g_taken);
		ui->AddEventSink<RE::MenuOpenCloseEvent>(&g_menus);
		SKSE::log::info("Listening for sitting down, opening containers and taking things");
	}
}
