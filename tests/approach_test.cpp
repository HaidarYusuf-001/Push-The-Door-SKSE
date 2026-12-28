// Auto open trigger test.
#include "ApproachMath.h"
#include <cstdio>

int main()
{
	using approach::IsApproaching;
	int fail = 0;
	const auto check = [&](bool a_got, bool a_want) { fail += a_got != a_want; };
	check(IsApproaching(20, 0, 150, 0, 60, 200), true);    // walking straight at it
	check(IsApproaching(20, 10, 150, 0, 60, 200), true);   // slightly angled
	check(IsApproaching(-20, 0, 150, 0, 60, 200), false);  // walking away
	check(IsApproaching(0, 20, 150, 0, 60, 200), false);   // walking past
	check(IsApproaching(1, 0, 150, 0, 60, 200), false);    // standing still
	check(IsApproaching(500, 0, 150, 0, 60, 200), false);  // teleport
	check(IsApproaching(20, 0, 250, 0, 60, 200), false);   // out of range
	check(IsApproaching(20, 0, 150, 0, 300, 200), false);  // another floor
	std::printf("%d/8 passed\n", 8 - fail);
	return fail ? 1 : 0;
}
