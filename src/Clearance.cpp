#include "Clearance.h"

#include "ClearanceMath.h"
#include "Settings.h"

// Casts rays along the path the door leaf would sweep, on both sides of the door.
extern Settings g_settings;

namespace
{
	using clearance::Point2;

	constexpr float kAngles[]{ 0.35f, 0.61f, 0.87f, 1.13f, 1.39f };  // 20 to 80 degrees, for walls and objects
	constexpr float kGroundAngles[]{ 0.35f, 0.61f, 0.87f, 1.13f, 1.39f, 1.57f };
	constexpr float kRadii[]{ 0.5f, 0.75f, 0.97f };
	constexpr float kGroundRadii[]{ 0.35f, 0.55f, 0.75f, 0.97f };
	constexpr float kHeights[]{ 24.0f, 64.0f, 104.0f };  // above the doorway floor
	constexpr float kProbeUp = 120.0f;                   // ground probes start this far above the floor
	constexpr float kProbeDown = 150.0f;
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

	struct Probe
	{
		RE::bhkWorld& world;
		RE::TESObjectREFR& door;
		RE::CFilter filter;

		// First obstacle from a_from to a_to. A rejected hit (actor, own door, ...) must not hide what lies behind it.
		std::optional<RE::NiPoint3> Cast(RE::NiPoint3 a_from, const RE::NiPoint3& a_to) const
		{
			const float scale = RE::bhkWorld::GetWorldScale();
			for (int attempt = 0; attempt < 4; ++attempt) {
				RE::bhkPickData pick;
				pick.rayInput.from = RE::hkVector4(a_from.x * scale, a_from.y * scale, a_from.z * scale, 0.0f);
				pick.rayInput.to = RE::hkVector4(a_to.x * scale, a_to.y * scale, a_to.z * scale, 0.0f);
				pick.rayInput.filterInfo = filter;
				world.PickObject(pick);

				const auto collidable = pick.rayOutput.rootCollidable;
				if (!collidable) break;
				const float t = pick.rayOutput.hitFraction;
				const auto along = [&](float a_t) {
					return RE::NiPoint3{ a_from.x + (a_to.x - a_from.x) * a_t, a_from.y + (a_to.y - a_from.y) * a_t,
						a_from.z + (a_to.z - a_from.z) * a_t };
				};
				if (IsObstacleLayer(collidable->GetCollisionLayer()) &&
					RE::TESHavokUtilities::FindCollidableRef(*collidable) != &door) {
					return along(t);
				}
				if (t >= 0.95f) break;
				a_from = along(t + 0.05f);  // continue just past the rejected hit
			}
			return std::nullopt;
		}

		// Height of the first surface below (a_point, a_top).
		std::optional<float> Surface(Point2 a_point, float a_top, float a_bottom) const
		{
			const auto hit = Cast({ a_point.x, a_point.y, a_top }, { a_point.x, a_point.y, a_bottom });
			return hit ? std::optional<float>(hit->z) : std::nullopt;
		}

		// Rays do not report a shape they start inside, so every segment is tested both ways.
		bool Crosses(Point2 a_from, Point2 a_to, float a_z) const
		{
			const RE::NiPoint3 a{ a_from.x, a_from.y, a_z }, b{ a_to.x, a_to.y, a_z };
			return Cast(a, b) || Cast(b, a);
		}
	};

	struct Side
	{
		bool blocked{ false };
		float rise{ 0.0f };  // highest surface found above the doorway floor
	};

	Side Sweep(const Probe& a_probe, Point2 a_hinge, Point2 a_arm, Point2 a_normal, float a_width, float a_sill)
	{
		Side side;
		const float maxRise = static_cast<float>(g_settings.maxGroundRise);

		// Rising ground and things standing on it: look straight down along the path.
		for (const float radius : kGroundRadii) {
			for (const float angle : kGroundAngles) {
				const auto point = clearance::ArcPoint(a_hinge, a_arm, a_normal, a_width * radius, angle);
				if (const auto z = a_probe.Surface(point, a_sill + kProbeUp, a_sill - kProbeDown)) {
					side.rise = (std::max)(side.rise, *z - a_sill);
					side.blocked = side.blocked || clearance::Raised(*z, a_sill, maxRise);
				}
			}
		}

		// Walls and hanging objects: cast along the path.
		for (const float height : kHeights) {
			for (const float radius : kRadii) {
				auto from = clearance::ArcPoint(a_hinge, a_arm, a_normal, a_width * radius, kAngles[0]);
				for (std::size_t i = 1; i < std::size(kAngles) && !side.blocked; ++i) {
					const auto to = clearance::ArcPoint(a_hinge, a_arm, a_normal, a_width * radius, kAngles[i]);
					side.blocked = a_probe.Crosses(from, to, a_sill + height);
					from = to;
				}
			}
		}
		return side;
	}
}

namespace Clearance
{
	Result Check(RE::TESObjectREFR& a_door, RE::Actor& a_actor, const std::vector<RE::NiAVObject*>& a_parts)
	{
		Result result;
		const auto cell = a_door.GetParentCell();
		const auto world = cell ? cell->GetbhkWorld() : nullptr;
		if (!world) return result;

		// Collide with whatever the actor would collide with.
		RE::CFilter filter{};
		a_actor.GetCollisionFilterInfo(filter);
		const Probe probe{ *world, a_door, filter };
		const auto position = a_actor.GetPosition();

		int leaves = 0;
		float sillLog = position.z, pushRise = 0.0f, pullRise = 0.0f;

		RE::BSReadLockGuard guard(world->worldLock);
		for (const auto part : a_parts) {
			const Point2 hinge{ part->world.translate.x, part->world.translate.y };
			const Point2 arm{ part->worldBound.center.x - hinge.x, part->worldBound.center.y - hinge.y };
			const float half = std::sqrt(arm.x * arm.x + arm.y * arm.y);
			if (half < 16.0f) continue;  // handles and other small parts
			const float width = (std::min)(half * 2.0f, kMaxWidth);
			++leaves;

			// Doorway floor: the lowest ground under the closed leaf. Model bounds are not used, because
			// some doors (farm gates) reach far below the visible leaf.
			std::optional<float> sill;
			for (const float share : { 0.25f, 0.5f, 0.75f }) {
				const Point2 point{ hinge.x + arm.x * 2.0f * share, hinge.y + arm.y * 2.0f * share };
				if (const auto z = probe.Surface(point, position.z + 80.0f, position.z - kProbeDown)) {
					sill = sill ? (std::min)(*sill, *z) : *z;
				}
			}
			sillLog = sill.value_or(position.z);

			const auto away = clearance::AwayNormal(hinge, arm, { position.x, position.y });
			const auto push = Sweep(probe, hinge, arm, away, width, sillLog);
			const auto pull = Sweep(probe, hinge, arm, { -away.x, -away.y }, width, sillLog);
			result.pushBlocked = result.pushBlocked || push.blocked;
			result.pullBlocked = result.pullBlocked || pull.blocked;
			pushRise = (std::max)(pushRise, push.rise);
			pullRise = (std::max)(pullRise, pull.rise);
		}

		if (g_settings.logDoors) {
			SKSE::log::info("Clearance {:08X}: parts={} leaves={} actorZ={:.0f} floor={:.0f} push(blocked={}, rise={:.0f}) pull(blocked={}, rise={:.0f})",
				a_door.GetFormID(), a_parts.size(), leaves, position.z, sillLog, result.pushBlocked, pushRise,
				result.pullBlocked, pullRise);
		}
		return result;
	}
}
