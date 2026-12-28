#pragma once
// Pure logic: is an actor that keeps trying to move going nowhere?

namespace stuck
{
	constexpr float kRadius = 60.0f;     // leaving this circle counts as progress
	constexpr float kWindow = 2.0f;      // seconds inside the circle before judging
	constexpr float kMovingShare = 0.6f;  // share of that time the actor was trying to move

	struct Tracker
	{
		float x{}, y{};
		float elapsed{};
		float moving{};
		bool started{ false };

		void Restart(float a_x, float a_y)
		{
			x = a_x;
			y = a_y;
			elapsed = moving = 0.0f;
			started = true;
		}

		bool Update(float a_x, float a_y, float a_seconds, bool a_tryingToMove)
		{
			const float dx = a_x - x, dy = a_y - y;
			if (!started || dx * dx + dy * dy > kRadius * kRadius) {
				Restart(a_x, a_y);
				return false;
			}
			elapsed += a_seconds;
			if (a_tryingToMove) moving += a_seconds;
			if (elapsed < kWindow) return false;
			const bool result = moving >= elapsed * kMovingShare;
			Restart(a_x, a_y);
			return result;
		}
	};
}
