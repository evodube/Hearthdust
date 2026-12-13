// Hearthdust - old places puff dust the first time you disturb them.
// Copyright (C) 2026 evodube. GPL-3.0 (LICENSE.txt).
#include "NifPatch.h"

#include <algorithm>
#include <cstring>
#include <set>
#include <string_view>

namespace NifPatch
{
	namespace
	{
		struct Reader
		{
			const std::vector<std::uint8_t>& b;
			std::size_t                      p = 0;
			bool                             bad = false;

			bool Need(std::size_t a_n)
			{
				if (bad || p + a_n > b.size()) {
					bad = true;
					return false;
				}
				return true;
			}
			template <class T>
			T Get()
			{
				T v{};
				if (Need(sizeof(T))) {
					std::memcpy(&v, b.data() + p, sizeof(T));
					p += sizeof(T);
				}
				return v;
			}
			std::string Sized(std::size_t a_n)
			{
				if (!Need(a_n)) {
					return {};
				}
				std::string s(reinterpret_cast<const char*>(b.data() + p), a_n);
				p += a_n;
				return s;
			}
			void Skip(std::size_t a_n)
			{
				if (Need(a_n)) {
					p += a_n;
				}
			}
		};

		template <class T>
		T Peek(const std::vector<std::uint8_t>& a_b, std::size_t a_at)
		{
			T v{};
			if (a_at + sizeof(T) <= a_b.size()) {
				std::memcpy(&v, a_b.data() + a_at, sizeof(T));
			}
			return v;
		}
		template <class T>
		void Poke(std::vector<std::uint8_t>& a_b, std::size_t a_at, T a_v)
		{
			if (a_at + sizeof(T) <= a_b.size()) {
				std::memcpy(a_b.data() + a_at, &a_v, sizeof(T));
			}
		}

		// NiTimeController: Next Controller, Flags, Frequency, Phase, Start Time, Stop Time, Target
		constexpr std::size_t kFlags = 4;
		constexpr std::size_t kPhase = 10;
		// NiSingleInterpController: Interpolator; NiPSysEmitterCtlr adds Modifier Name, then Visibility Interpolator
		constexpr std::size_t kInterp = 26;
		constexpr std::size_t kVisInterp = 34;

		// controller flags: bit 0 app-init timing, bits 1-2 cycle type (2: clamp), bit 5 driven by a manager
		constexpr std::uint16_t kAppInit = 0x0001;
		constexpr std::uint16_t kCycleMask = 0x0006;
		constexpr std::uint16_t kClamp = 0x0004;
		constexpr std::uint16_t kManagerControlled = 0x0020;

		// an emitter's shortest "on" spell, in seconds: a few frames (the game's own arrow-dust impact uses 0.067)
		constexpr float kShortestPulse = 0.1f;

		// controllers whose one interpolator sits right after NiTimeController's fields
		const std::set<std::string, std::less<>> kSingleInterp = {
			"NiPSysEmitterCtlr", "NiPSysModifierActiveCtlr", "NiPSysEmitterSpeedCtlr", "NiPSysEmitterInitialRadiusCtlr",
			"NiPSysEmitterLifeSpanCtlr", "NiPSysEmitterDeclinationCtlr", "NiPSysEmitterDeclinationVarCtlr", "NiPSysEmitterPlanarAngleCtlr",
			"NiPSysEmitterPlanarAngleVarCtlr", "NiPSysGravityStrengthCtlr", "NiPSysInitialRotSpeedCtlr", "NiPSysInitialRotSpeedVarCtlr",
			"NiPSysInitialRotAngleCtlr", "NiPSysInitialRotAngleVarCtlr", "NiPSysFieldMagnitudeCtlr", "NiPSysFieldAttenuationCtlr",
			"NiPSysFieldMaxDistanceCtlr", "NiPSysAirFieldAirFrictionCtlr", "NiPSysAirFieldInheritVelocityCtlr", "NiPSysAirFieldSpreadCtlr",
			"BSEffectShaderPropertyFloatController", "BSEffectShaderPropertyColorController", "BSLightingShaderPropertyFloatController",
			"BSLightingShaderPropertyColorController", "BSNiAlphaPropertyTestRefController", "NiAlphaController", "NiVisController",
			"NiTransformController", "NiKeyframeController", "NiMaterialColorController", "NiTextureTransformController"
		};
	}

	Result SelfRunning(const std::vector<std::uint8_t>& a_nif)
	{
		Result r;
		Reader in{ a_nif };

		// ---- header ----
		const auto nl = std::find(a_nif.begin(), a_nif.end(), std::uint8_t('\n'));
		if (nl == a_nif.end()) {
			r.error = "not a NIF";
			return r;
		}
		in.p = static_cast<std::size_t>(nl - a_nif.begin()) + 1;
		const auto version = in.Get<std::uint32_t>();
		const auto endian = in.Get<std::uint8_t>();
		const auto userVersion = in.Get<std::uint32_t>();
		const auto numBlocks = in.Get<std::uint32_t>();
		const auto bsVersion = in.Get<std::uint32_t>();
		if (version != 0x14020007 || endian != 1 || userVersion != 12 || bsVersion != 100) {
			r.error = "not a Skyrim SE mesh (version " + std::to_string(version) + ", BS version " + std::to_string(bsVersion) + ")";
			return r;
		}
		for (int i = 0; i < 3; ++i) {  // author, process script, export script
			in.Skip(in.Get<std::uint8_t>());
		}
		const auto               numTypes = in.Get<std::uint16_t>();
		std::vector<std::string> types(numTypes);
		for (auto& t : types) {
			t = in.Sized(in.Get<std::uint32_t>());
		}
		std::vector<std::uint16_t> typeOf(numBlocks);
		for (auto& t : typeOf) {
			t = static_cast<std::uint16_t>(in.Get<std::uint16_t>() & 0x7FFF);
		}
		const std::size_t          sizesAt = in.p;
		std::vector<std::uint32_t> sizes(numBlocks);
		for (auto& s : sizes) {
			s = in.Get<std::uint32_t>();
		}
		const std::size_t        afterSizes = in.p;
		const auto               numStrings = in.Get<std::uint32_t>();
		std::vector<std::string> strings(numStrings);
		in.Skip(4);  // longest string
		for (auto& s : strings) {
			s = in.Sized(in.Get<std::uint32_t>());
		}
		in.Skip(4u * in.Get<std::uint32_t>());  // groups
		if (in.bad) {
			r.error = "header cut short";
			return r;
		}
		const std::size_t blocksAt = in.p;

		std::vector<std::vector<std::uint8_t>> blocks(numBlocks);
		std::vector<std::string_view>          typeName(numBlocks);
		for (std::uint32_t i = 0; i < numBlocks; ++i) {
			if (typeOf[i] >= types.size() || !in.Need(sizes[i])) {
				r.error = "block " + std::to_string(i) + " is broken";
				return r;
			}
			blocks[i].assign(a_nif.begin() + static_cast<std::ptrdiff_t>(in.p), a_nif.begin() + static_cast<std::ptrdiff_t>(in.p + sizes[i]));
			typeName[i] = types[typeOf[i]];
			in.p += sizes[i];
		}
		const std::vector<std::uint8_t> footer(a_nif.begin() + static_cast<std::ptrdiff_t>(in.p), a_nif.end());

		auto str = [&](std::int32_t a_i) -> std::string_view {
			return a_i >= 0 && static_cast<std::uint32_t>(a_i) < strings.size() ? std::string_view(strings[a_i]) : std::string_view{};
		};
		auto valid = [&](std::int32_t a_i) { return a_i >= 0 && static_cast<std::uint32_t>(a_i) < numBlocks; };

		// ---- each sequence's channels go straight onto their controllers ----
		std::set<std::uint32_t> rewired;
		for (std::uint32_t i = 0; i < numBlocks; ++i) {
			if (typeName[i] != "NiControllerSequence") {
				continue;
			}
			auto&             seq = blocks[i];
			const auto        count = Peek<std::uint32_t>(seq, 4);
			const std::size_t first = 12;
			constexpr std::size_t kBlock = 29;  // interpolator, controller, priority, 5 strings
			if (first + count * kBlock + 28 > seq.size()) {
				r.error = "sequence " + std::to_string(i) + " doesn't read as expected";
				return r;
			}
			for (std::uint32_t c = 0; c < count; ++c) {
				const std::size_t at = first + c * kBlock;
				const auto        interp = Peek<std::int32_t>(seq, at);
				const auto        ctrl = Peek<std::int32_t>(seq, at + 4);
				if (!valid(ctrl) || !valid(interp)) {
					continue;
				}
				const auto ctrlType = typeName[ctrl];
				if (!kSingleInterp.contains(ctrlType)) {
					r.error = "sequence drives a " + std::string(ctrlType) + ", which can't run on its own";
					return r;
				}
				const auto interpID = str(Peek<std::int32_t>(seq, at + 25));
				const bool visibility = ctrlType == "NiPSysEmitterCtlr" && interpID == "EmitterActive";
				Poke<std::int32_t>(blocks[ctrl], visibility ? kVisInterp : kInterp, interp);
				rewired.insert(static_cast<std::uint32_t>(ctrl));
				// the sequence lets go of the channel entirely: no controller, no interpolator, no names to find it by
				Poke<std::int32_t>(seq, at, -1);
				Poke<std::int32_t>(seq, at + 4, -1);
				for (std::size_t s = 0; s < 5; ++s) {
					Poke<std::int32_t>(seq, at + 9 + s * 4, -1);
				}
			}
			Poke<std::int32_t>(seq, first + count * kBlock + 24, -1);  // its manager
			++r.sequences;
		}
		if (r.sequences == 0 || rewired.empty()) {
			r.error = "no controller sequence to take the timing from";
			return r;
		}

		// ---- the controllers: on their own clock from the moment the effect appears, once ----
		for (std::uint32_t i = 0; i < numBlocks; ++i) {
			if (!rewired.contains(i) && typeName[i] != "NiPSysUpdateCtlr") {
				continue;
			}
			auto&      c = blocks[i];
			const auto flags = Peek<std::uint16_t>(c, kFlags);
			Poke<std::uint16_t>(c, kFlags, static_cast<std::uint16_t>((flags & ~(kManagerControlled | kCycleMask)) | kClamp | kAppInit));
			Poke<float>(c, kPhase, 0.0f);
			if (rewired.contains(i)) {
				++r.controllers;
			}
		}

		// ---- an emitter switched on for a mere instant (the burst's slow cloud: on at 0, off at 0.00001 s, at a huge
		// birth rate) relies on how the sequence stepped it. On its own clock the first update may see no time pass, so
		// the instant gets stretched to a few frames; the particle cap keeps the cloud the same size. ----
		for (const auto i : rewired) {
			if (typeName[i] != "NiPSysEmitterCtlr") {
				continue;
			}
			const auto vis = Peek<std::int32_t>(blocks[i], kVisInterp);
			if (!valid(vis) || (typeName[vis] != "NiBoolInterpolator" && typeName[vis] != "NiBoolTimelineInterpolator")) {
				continue;
			}
			const auto data = Peek<std::int32_t>(blocks[vis], 1);  // after its own value
			if (!valid(data) || typeName[data] != "NiBoolData") {
				continue;
			}
			auto&      d = blocks[data];
			const auto keys = Peek<std::uint32_t>(d, 0);
			const auto interp = Peek<std::uint32_t>(d, 4);
			if (keys < 2 || (interp != 1 && interp != 5) || 8 + keys * 5 > d.size()) {
				continue;  // only plain time + value keys
			}
			auto time = [&](std::uint32_t a_k) { return Peek<float>(d, 8 + a_k * 5); };
			auto value = [&](std::uint32_t a_k) { return Peek<std::uint8_t>(d, 8 + a_k * 5 + 4); };
			for (std::uint32_t k = 0; k + 1 < keys; ++k) {
				if (value(k) == 0 || value(k + 1) != 0) {
					continue;
				}
				const float on = time(k), off = time(k + 1);
				const float later = k + 2 < keys ? time(k + 2) : on + 1.0f;
				const float wanted = std::min(on + kShortestPulse, later);
				if (off - on < kShortestPulse && wanted > off) {
					Poke<float>(d, 8 + (k + 1) * 5, wanted);
					++r.widened;
				}
			}
		}

		// ---- the manager keeps no sequences, so nothing hooks the controllers back to it ----
		for (std::uint32_t i = 0; i < numBlocks; ++i) {
			if (typeName[i] != "NiControllerManager") {
				continue;
			}
			auto&             m = blocks[i];
			const std::size_t countAt = 27;  // after NiTimeController and Cumulative
			const auto        count = Peek<std::uint32_t>(m, countAt);
			if (countAt + 4 + count * 4 + 4 > m.size()) {
				r.error = "controller manager doesn't read as expected";
				return r;
			}
			std::vector<std::uint8_t> out(m.begin(), m.begin() + countAt);
			out.insert(out.end(), { 0, 0, 0, 0 });
			out.insert(out.end(), m.begin() + static_cast<std::ptrdiff_t>(countAt + 4 + count * 4), m.end());
			m = std::move(out);
		}

		// ---- write it back out: the same header with the new block sizes ----
		auto& o = r.bytes;
		o.assign(a_nif.begin(), a_nif.begin() + static_cast<std::ptrdiff_t>(sizesAt));
		for (const auto& b : blocks) {
			const auto s = static_cast<std::uint32_t>(b.size());
			o.insert(o.end(), reinterpret_cast<const std::uint8_t*>(&s), reinterpret_cast<const std::uint8_t*>(&s) + 4);
		}
		o.insert(o.end(), a_nif.begin() + static_cast<std::ptrdiff_t>(afterSizes), a_nif.begin() + static_cast<std::ptrdiff_t>(blocksAt));
		for (const auto& b : blocks) {
			o.insert(o.end(), b.begin(), b.end());
		}
		o.insert(o.end(), footer.begin(), footer.end());
		r.ok = true;
		return r;
	}
}
