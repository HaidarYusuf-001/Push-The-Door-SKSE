#pragma once

namespace AutoOpen
{
	void Tick(RE::PlayerCharacter& a_player);  // called every frame on the main thread
	void Reset();                              // forget runtime state (new game / load)
}
