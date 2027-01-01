#include "Passable.h"

#include "ClearanceMath.h"
#include "DoorSwing.h"

// One registry for every reason, so the original collision layer is recorded only once.
// Nothing is saved: reloading the 3D also restores normal collision.
namespace
{
	using RE::FormID;
	using OpenState = RE::BGSOpenCloseForm::OPEN_STATE;

	constexpr float kCheckInterval = 0.1f;
	constexpr float kPullMin = 1.5f;
	constexpr float kPullMax = 10.0f;
	constexpr float kStuckMin = 4.0f;
	constexpr float kStuckMax = 20.0f;
	constexpr float kTouchDistance = 40.0f;  // actor radius plus a margin
	constexpr float kMaxHeight = 128.0f;

	struct SavedLayer
	{
		RE::NiPointer<RE::NiAVObject> object;
		RE::COL_LAYER layer;
	};

	struct Entry
	{
		RE::ObjectRefHandle door;
		std::vector<SavedLayer> parts;
		float age;  // seconds of game time, so pausing does not expire it
		Passable::Reason reason;
	};

	std::unordered_map<FormID, Entry> g_entries;
	float g_sinceCheck{};

	// Parents are listed before children, so restoring in the same order is safe.
	void CollectLayers(RE::NiAVObject* a_object, std::vector<SavedLayer>& a_out, int a_depth = 0)
	{
		if (!a_object || a_depth > 8) return;
		if (const auto collision = a_object->GetCollisionObject()) {
			if (const auto body = collision->body.get()) {
				if (const auto havok = static_cast<RE::hkpWorldObject*>(body->referencedObject.get())) {
					a_out.push_back({ RE::NiPointer<RE::NiAVObject>(a_object), havok->GetCollidable()->GetCollisionLayer() });
				}
			}
		}
		if (const auto node = a_object->AsNode()) {
			for (auto& child : node->GetChildren()) CollectLayers(child.get(), a_out, a_depth + 1);
		}
	}

	void Restore(Entry& a_entry)
	{
		for (auto& part : a_entry.parts) part.object->SetCollisionLayer(part.layer);
	}

	// Is any actor close enough to be caught inside the door?
	bool Occupied(RE::TESObjectREFR& a_door, RE::PlayerCharacter& a_player)
	{
		if (Passable::Touches(a_door, a_player.GetPosition())) return true;
		const auto lists = RE::ProcessLists::GetSingleton();
		if (!lists) return false;
		for (const auto& handle : lists->highActorHandles) {
			const auto actor = handle.get();
			if (actor && actor->Get3D() && !actor->IsDead() && Passable::Touches(a_door, actor->GetPosition())) return true;
		}
		return false;
	}

	bool Finished(Entry& a_entry, RE::TESObjectREFR& a_door, RE::PlayerCharacter& a_player)
	{
		const float elapsed = a_entry.age;
		const auto state = RE::BGSOpenCloseForm::GetOpenState(&a_door);
		if (a_entry.reason == Passable::Reason::kPull) {
			if (elapsed >= kPullMax) return true;
			return elapsed >= kPullMin && state != OpenState::kOpening && !Occupied(a_door, a_player);
		}
		if (state != OpenState::kOpen && state != OpenState::kOpening) return true;
		if (elapsed >= kStuckMax) return true;
		return elapsed >= kStuckMin && !Occupied(a_door, a_player);
	}
}

namespace Passable
{
	void Start(RE::TESObjectREFR& a_door, Reason a_reason)
	{
		const auto id = a_door.GetFormID();
		const auto root = a_door.Get3D();
		if (!root || g_entries.contains(id)) return;

		Entry entry{ a_door.GetHandle(), {}, 0.0f, a_reason };
		for (const auto part : DoorSwing::AnimatedNodes(root)) CollectLayers(part, entry.parts);
		if (entry.parts.empty()) return;
		for (auto& part : entry.parts) part.object->SetCollisionLayer(RE::COL_LAYER::kNonCollidable);
		SKSE::log::info("Door {:08X}: collision off, {} ({} parts)", id,
			a_reason == Reason::kPull ? "pulling" : "stuck NPC", entry.parts.size());
		g_entries.emplace(id, std::move(entry));
	}

	bool IsActive(RE::FormID a_door) { return g_entries.contains(a_door); }

	bool Touches(RE::TESObjectREFR& a_door, const RE::NiPoint3& a_position)
	{
		const auto root = a_door.Get3D();
		if (!root) return false;
		for (const auto part : DoorSwing::AnimatedNodes(root)) {
			const auto& center = part->worldBound.center;
			const clearance::Point2 hinge{ part->world.translate.x, part->world.translate.y };
			const clearance::Point2 tip{ center.x * 2.0f - hinge.x, center.y * 2.0f - hinge.y };
			if (std::fabs(center.z - a_position.z) > kMaxHeight + part->worldBound.radius) continue;
			if (clearance::SegmentDistance({ a_position.x, a_position.y }, hinge, tip) <= kTouchDistance) return true;
		}
		return false;
	}

	void Tick(RE::PlayerCharacter& a_player, float a_delta)
	{
		if (g_entries.empty()) return;
		for (auto& [id, entry] : g_entries) entry.age += a_delta;
		g_sinceCheck += a_delta;
		if (g_sinceCheck < kCheckInterval) return;
		g_sinceCheck = 0.0f;

		for (auto it = g_entries.begin(); it != g_entries.end();) {
			const auto door = it->second.door.get();
			const bool unloaded = !door || !door->Get3D();  // new 3D has normal collision
			if (unloaded || Finished(it->second, *door, a_player)) {
				Restore(it->second);
				it = g_entries.erase(it);
			} else {
				++it;
			}
		}
	}

	void Reset()
	{
		for (auto& [id, entry] : g_entries) Restore(entry);
		g_entries.clear();
		g_sinceCheck = 0.0f;
	}
}
