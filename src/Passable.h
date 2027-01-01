#pragma once

// Temporarily turns off the collision of a door's moving parts. Main thread only.
namespace Passable
{
	enum class Reason
	{
		kPull,     // until the opening animation has finished
		kStuckNPC  // for a few seconds
	};

	void Start(RE::TESObjectREFR& a_door, Reason a_reason);  // ignored if already passable
	bool IsActive(RE::FormID a_door);
	bool Touches(RE::TESObjectREFR& a_door, const RE::NiPoint3& a_position);  // close to a moving part?
	void Tick(RE::PlayerCharacter& a_player, float a_delta);
	void Reset();  // restore everything
}
