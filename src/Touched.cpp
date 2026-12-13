// Hearthdust - old places puff dust the first time you disturb them.
// Copyright (C) 2026 evodube. GPL-3.0 (LICENSE.txt).
#include "Touched.h"

#include "Settings.h"

namespace Touched
{
	namespace
	{
		constexpr std::uint32_t kID = 'HDST';
		constexpr std::uint32_t kRecord = 'TCHD';
		constexpr std::uint32_t kVersion = 1;
		constexpr std::size_t   kMaxEntries = 8192;  // a long playthrough's worth of crypts within a few weeks

		std::mutex                                g_lock;
		std::unordered_map<RE::FormID, float>     g_when;  // ref -> game day it was disturbed

		float Now()
		{
			const auto* cal = RE::Calendar::GetSingleton();
			return cal ? cal->GetDaysPassed() : 0.0f;
		}

		// settled: dusty again after the INI's days; an earlier save (time going backwards) counts as settled too
		bool Settled(float a_when, float a_now)
		{
			const float days = Settings::Get().settleDays;
			return a_now < a_when - 0.01f || a_now - a_when >= days;
		}

		// drops what has settled (and, past the cap, the oldest)
		void Prune(float a_now)
		{
			std::erase_if(g_when, [&](const auto& a_kv) { return Settled(a_kv.second, a_now); });
			while (g_when.size() > kMaxEntries) {
				g_when.erase(std::ranges::min_element(g_when, {}, [](const auto& a_kv) { return a_kv.second; }));
			}
		}

		void OnSave(SKSE::SerializationInterface* a_s)
		{
			std::scoped_lock l(g_lock);
			Prune(Now());
			if (!a_s->OpenRecord(kRecord, kVersion)) {
				return;
			}
			a_s->WriteRecordData(static_cast<std::uint32_t>(g_when.size()));
			for (const auto& [id, when] : g_when) {
				a_s->WriteRecordData(id);
				a_s->WriteRecordData(when);
			}
		}

		void OnLoad(SKSE::SerializationInterface* a_s)
		{
			std::scoped_lock l(g_lock);
			g_when.clear();
			std::uint32_t type, version, length;
			while (a_s->GetNextRecordInfo(type, version, length)) {
				if (type != kRecord || version != kVersion) {
					continue;
				}
				std::uint32_t n = 0;
				a_s->ReadRecordData(n);
				for (std::uint32_t i = 0; i < n; ++i) {
					RE::FormID id = 0;
					float      when = 0.0f;
					a_s->ReadRecordData(id);
					a_s->ReadRecordData(when);
					// refs from a plugin that's gone (or moved in the load order) are looked up again, or dropped
					if (a_s->ResolveFormID(id, id)) {
						g_when[id] = when;
					}
				}
			}
			SKSE::log::info("Loaded {} disturbed objects still settling", g_when.size());
		}

		void OnRevert(SKSE::SerializationInterface*)
		{
			std::scoped_lock l(g_lock);
			g_when.clear();
		}
	}

	bool Disturb(RE::TESObjectREFR* a_ref)
	{
		if (!a_ref) {
			return false;
		}
		const float      now = Now();
		std::scoped_lock l(g_lock);
		const auto       id = a_ref->GetFormID();
		if (const auto it = g_when.find(id); it != g_when.end() && !Settled(it->second, now)) {
			return false;
		}
		g_when[id] = now;
		if (g_when.size() > kMaxEntries) {
			Prune(now);
		}
		return true;
	}

	float DaysSince(RE::FormID a_ref)
	{
		const float      now = Now();
		std::scoped_lock l(g_lock);
		const auto       it = g_when.find(a_ref);
		return it == g_when.end() || Settled(it->second, now) ? -1.0f : now - it->second;
	}

	std::size_t Count()
	{
		std::scoped_lock l(g_lock);
		return g_when.size();
	}

	void ForgetAll()
	{
		std::scoped_lock l(g_lock);
		g_when.clear();
	}

	void RegisterSerialization()
	{
		auto* s = SKSE::GetSerializationInterface();
		s->SetUniqueID(kID);
		s->SetSaveCallback(OnSave);
		s->SetLoadCallback(OnLoad);
		s->SetRevertCallback(OnRevert);
	}
}
