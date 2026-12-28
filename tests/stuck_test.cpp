// Stuck NPC detection test.
#include "StuckMath.h"
#include <cstdio>

// Runs 4 seconds of checks and reports whether the actor was ever judged stuck.
static bool Run(float a_speed, bool a_moving, float a_wobble)
{
	stuck::Tracker tracker;
	float x = 0.0f;
	bool result = false;
	for (int i = 0; i < 16; ++i) {
		x += a_speed * 0.25f;
		result |= tracker.Update(x + (i % 2 ? a_wobble : 0.0f), 0.0f, 0.25f, a_moving);
	}
	return result;
}

int main()
{
	int fail = 0;
	fail += Run(0.0f, true, 0.0f) != true;     // walking in place
	fail += Run(0.0f, true, 30.0f) != true;    // bouncing off the door
	fail += Run(0.0f, false, 0.0f) != false;   // standing idle
	fail += Run(100.0f, true, 0.0f) != false;  // walking past
	fail += Run(40.0f, true, 0.0f) != false;   // slow but making progress
	std::printf("%d/5 passed\n", 5 - fail);
	return fail ? 1 : 0;
}
