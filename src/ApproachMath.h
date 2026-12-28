#pragma once
// Pure math: is an actor walking toward a door?
#include <cmath>

namespace approach
{
	constexpr float kMinStep = 4.0f;    // ignore actors standing still (units per check)
	constexpr float kMaxStep = 150.0f;  // ignore teleports
	constexpr float kMinCos = 0.7f;     // movement must be within about 45 degrees of the door
	constexpr float kMaxHeight = 128.0f;

	// (stepX, stepY): movement since the last check. (toX, toY): actor to door.
	// height: door centre Z minus actor feet Z.
	inline bool IsApproaching(float stepX, float stepY, float toX, float toY, float height, float range)
	{
		const float step = std::sqrt(stepX * stepX + stepY * stepY);
		const float distance = std::sqrt(toX * toX + toY * toY);
		if (step < kMinStep || step > kMaxStep) return false;
		if (distance > range || distance < 1.0f || std::fabs(height) > kMaxHeight) return false;
		return (stepX * toX + stepY * toY) / (step * distance) >= kMinCos;
	}
}
