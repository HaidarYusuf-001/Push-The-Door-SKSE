#pragma once

namespace Unstuck
{
	void Tick(RE::PlayerCharacter& a_player);  // called every frame on the main thread
	void Reset();                              // restore collision and forget everything
}
