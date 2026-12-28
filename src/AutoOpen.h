#pragma once

namespace AutoOpen
{
	void Install();  // only called when bAutoOpen=1
	void Reset();    // forget runtime state (new game / load)
}
