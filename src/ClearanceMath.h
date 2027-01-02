#pragma once
// Pure geometry for the obstacle check, so it can be unit tested on its own.
#include <algorithm>
#include <cmath>

namespace clearance
{
	struct Point2
	{
		float x{}, y{};
	};

	// Unit normal of the closed door pointing AWAY from the actor. arm: hinge to leaf centre.
	inline Point2 AwayNormal(Point2 a_hinge, Point2 a_arm, Point2 a_actor)
	{
		const float length = std::sqrt(a_arm.x * a_arm.x + a_arm.y * a_arm.y);
		Point2 n{ -a_arm.y / length, a_arm.x / length };
		const float side = (a_actor.x - a_hinge.x - a_arm.x) * n.x + (a_actor.y - a_hinge.y - a_arm.y) * n.y;
		if (side > 0.0f) n = { -n.x, -n.y };
		return n;
	}

	// Point of the leaf at a_radius from the hinge after swinging a_angle radians toward a_normal.
	inline Point2 ArcPoint(Point2 a_hinge, Point2 a_arm, Point2 a_normal, float a_radius, float a_angle)
	{
		const float length = std::sqrt(a_arm.x * a_arm.x + a_arm.y * a_arm.y);
		const float c = std::cos(a_angle) * a_radius, s = std::sin(a_angle) * a_radius;
		return { a_hinge.x + a_arm.x / length * c + a_normal.x * s, a_hinge.y + a_arm.y / length * c + a_normal.y * s };
	}

	// Which way should the door go? Pull only if pushing is blocked and pulling is not.
	// With both sides blocked the door keeps its vanilla direction.
	inline bool WantTowardActor(bool a_pushBlocked, bool a_pullBlocked, bool a_vanillaToward)
	{
		if (!a_pushBlocked) return false;
		return a_pullBlocked ? a_vanillaToward : true;
	}

	// Would the leaf scrape a surface at a_surface, with the doorway floor at a_sill?
	inline bool Raised(float a_surface, float a_sill, float a_maxRise) { return a_surface - a_sill > a_maxRise; }

	// Horizontal distance from a point to the segment a-b.
	inline float SegmentDistance(Point2 a_point, Point2 a, Point2 b)
	{
		const float dx = b.x - a.x, dy = b.y - a.y;
		const float length = dx * dx + dy * dy;
		const float t = length > 0.0f ? std::clamp(((a_point.x - a.x) * dx + (a_point.y - a.y) * dy) / length, 0.0f, 1.0f) : 0.0f;
		const float ex = a_point.x - (a.x + dx * t), ey = a_point.y - (a.y + dy * t);
		return std::sqrt(ex * ex + ey * ey);
	}
}
