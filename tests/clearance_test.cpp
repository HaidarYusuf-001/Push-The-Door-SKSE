// Obstacle check geometry test.
#include "ClearanceMath.h"
#include <cstdio>
#include <initializer_list>

using namespace clearance;

int main()
{
	int fail = 0, total = 0;
	const auto check = [&](bool a_ok) { ++total; fail += !a_ok; };

	const Point2 hinge{ 10, 20 }, arm{ 50, 0 };
	for (const float side : { 80.0f, -80.0f }) {
		const Point2 actor{ 60, 20 + side };
		const auto away = AwayNormal(hinge, arm, actor);
		check(away.y * side < 0.0f);
		check(ArcPoint(hinge, arm, away, 100, 1.5f).y * side < 20 * side);  // swept area is opposite the actor
	}
	// pushBlocked, pullBlocked, vanillaToward -> toward actor?
	for (const bool vanilla : { false, true }) {
		check(!WantTowardActor(false, false, vanilla));
		check(!WantTowardActor(false, true, vanilla));
		check(WantTowardActor(true, false, vanilla));
		check(WantTowardActor(true, true, vanilla) == vanilla);
	}
	check(SegmentDistance({ 5, 10 }, { 0, 0 }, { 10, 0 }) == 10.0f);
	check(SegmentDistance({ 13, 4 }, { 0, 0 }, { 10, 0 }) == 5.0f);
	check(!Raised(110, 100, 20));  // small bump
	check(Raised(150, 100, 20));   // ground climbing in front of a gate
	check(!Raised(60, 100, 20));   // ground dropping away
	std::printf("%d/%d passed\n", total - fail, total);
	return fail ? 1 : 0;
}
