#include "Clearance.h"

#include "ClearanceMath.h"

// Casts short rays along the path the door leaf would sweep, on both sides of the door.
namespace
{
	using clearance::Point2;

	constexpr float kStartAngle = 0.35f;  // 20 degrees: stay clear of the frame and the leaf itself
	constexpr float kStepAngle = 0.26f;   // 15 degrees
	constexpr int kSteps = 4;             // up to about 80 degrees: further would catch walls beside the hinge
	constexpr float kRadii[]{ 0.5f, 0.75f, 0.97f };
	constexpr float kHeights[]{ 0.0f, 0.4f, 0.75f };  // share of the door height
	constexpr float kFloorMargin = 16.0f;             // ignore door sills and small bumps
	constexpr float kMaxWidth = 256.0f;

	bool IsObstacleLayer(RE::COL_LAYER a_layer)
	{
		using Layer = RE::COL_LAYER;
		switch (a_layer) {
		case Layer::kStatic:
		case Layer::kAnimStatic:
		case Layer::kTransparent:
		case Layer::kClutter:
		case Layer::kTrees:
		case Layer::kProps:
		case Layer::kTerrain:
		case Layer::kTrap:
		case Layer::kGround:
		case Layer::kDebrisLarge:
			return true;
		default:
			return false;  // actors, triggers, invisible helpers
		}
	}

	// One direction. A rejected hit (actor, own door, ...) must not hide what lies behind it.
	bool Cast(RE::bhkWorld& a_world, RE::TESObjectREFR& a_door, RE::CFilter a_filter, Point2 a_from, Point2 a_to, float a_z)
	{
		const float scale = RE::bhkWorld::GetWorldScale();
		for (int attempt = 0; attempt < 3; ++attempt) {
			RE::bhkPickData pick;
			pick.rayInput.from = RE::hkVector4(a_from.x * scale, a_from.y * scale, a_z * scale, 0.0f);
			pick.rayInput.to = RE::hkVector4(a_to.x * scale, a_to.y * scale, a_z * scale, 0.0f);
			pick.rayInput.filterInfo = a_filter;
			a_world.PickObject(pick);

			const auto collidable = pick.rayOutput.rootCollidable;
			if (!collidable) return false;
			if (IsObstacleLayer(collidable->GetCollisionLayer()) &&
				RE::TESHavokUtilities::FindCollidableRef(*collidable) != &a_door) {
				return true;
			}
			// continue just past the rejected hit
			const float t = (std::min)(pick.rayOutput.hitFraction + 0.05f, 1.0f);
			if (t >= 1.0f) return false;
			a_from = { a_from.x + (a_to.x - a_from.x) * t, a_from.y + (a_to.y - a_from.y) * t };
		}
		return false;
	}

	// Rays do not report a shape they start inside, so every segment is tested both ways.
	bool Hit(RE::bhkWorld& a_world, RE::TESObjectREFR& a_door, RE::CFilter a_filter, Point2 a_from, Point2 a_to, float a_z)
	{
		return Cast(a_world, a_door, a_filter, a_from, a_to, a_z) || Cast(a_world, a_door, a_filter, a_to, a_from, a_z);
	}
}

namespace Clearance
{
	Result Check(RE::TESObjectREFR& a_door, RE::Actor& a_actor, const std::vector<RE::NiAVObject*>& a_parts)
	{
		Result result;
		const auto cell = a_door.GetParentCell();
		const auto world = cell ? cell->GetbhkWorld() : nullptr;
		const auto base = a_door.GetBaseObject();
		const auto door = base ? base->As<RE::TESObjectDOOR>() : nullptr;
		if (!world || !door) return result;

		// Collide with whatever the actor would collide with.
		RE::CFilter filter{};
		a_actor.GetCollisionFilterInfo(filter);

		const float scale = a_door.GetScale();
		const float bottom = a_door.GetPosition().z + door->boundData.boundMin.z * scale;
		float height = (door->boundData.boundMax.z - door->boundData.boundMin.z) * scale;
		if (height <= 0.0f) height = 128.0f;
		const auto position = a_actor.GetPosition();

		RE::BSReadLockGuard guard(world->worldLock);
		for (const auto part : a_parts) {
			const Point2 hinge{ part->world.translate.x, part->world.translate.y };
			const Point2 arm{ part->worldBound.center.x - hinge.x, part->worldBound.center.y - hinge.y };
			const float half = std::sqrt(arm.x * arm.x + arm.y * arm.y);
			if (half < 16.0f) continue;  // handles and other small parts
			const float width = (std::min)(half * 2.0f, kMaxWidth);

			const auto away = clearance::AwayNormal(hinge, arm, { position.x, position.y });
			const auto sweepBlocked = [&](Point2 a_normal) {
				for (const float share : kHeights) {
					const float z = bottom + (std::max)(height * share, kFloorMargin);
					for (const float radius : kRadii) {
						auto from = clearance::ArcPoint(hinge, arm, a_normal, width * radius, kStartAngle);
						for (int i = 1; i <= kSteps; ++i) {
							const auto to = clearance::ArcPoint(hinge, arm, a_normal, width * radius, kStartAngle + kStepAngle * i);
							if (Hit(*world, a_door, filter, from, to, z)) return true;
							from = to;
						}
					}
				}
				return false;
			};
			result.pushBlocked = result.pushBlocked || sweepBlocked(away);
			result.pullBlocked = result.pullBlocked || sweepBlocked({ -away.x, -away.y });
		}
		return result;
	}
}
