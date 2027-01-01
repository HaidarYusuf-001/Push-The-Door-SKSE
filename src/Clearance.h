#pragma once

namespace Clearance
{
	struct Result
	{
		bool pushBlocked{ false };  // something is in the way on the far side
		bool pullBlocked{ false };  // something is in the way on the actor's side
	};

	// Call while the door is still closed. a_parts are its moving nodes.
	Result Check(RE::TESObjectREFR& a_door, RE::Actor& a_actor, const std::vector<RE::NiAVObject*>& a_parts);
}
