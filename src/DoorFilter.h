#pragma once

namespace DoorFilter
{
	// Ordinary swinging doors only: never load, sliding, hidden, automatic or blocked doors.
	inline bool IsEligible(RE::TESObjectREFR& a_ref)
	{
		const auto base = a_ref.GetBaseObject();
		const auto door = base ? base->As<RE::TESObjectDOOR>() : nullptr;
		if (!door) return false;
		using Flag = RE::TESObjectDOOR::Flag;
		if (door->flags.any(Flag::kAutomatic) || door->flags.any(Flag::kHidden) || door->flags.any(Flag::kSliding)) return false;
		if (a_ref.IsDisabled() || a_ref.IsDeleted() || a_ref.IsMarkedForDeletion()) return false;
		if (a_ref.extraList.HasType<RE::ExtraTeleport>()) return false;
		return !a_ref.IsActivationBlocked();
	}
}
