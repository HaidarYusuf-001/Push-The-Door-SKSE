#include "Unstuck.h"

#include "DoorFilter.h"
#include "DoorSwing.h"
#include "StuckMath.h"

// When an NPC keeps walking into an open door leaf, that leaf stops colliding for a few seconds.
// Only the animated parts change, never the frame. Nothing is saved: reloading the 3D restores it.
// Everything runs on the main thread, so no lock is needed.
namespace
{
	using Clock = std::chrono::steady_clock;
	using RE::FormID;
	using OpenState = RE::BGSOpenCloseForm::OPEN_STATE;

	constexpr auto kCheckInterval = 250ms;
	constexpr auto kScanInterval = 1s;
	constexpr auto kMinDisabled = 4s;
	constexpr auto kMaxDisabled = 20s;
	constexpr float kCheckSeconds = 0.25f;
	constexpr float kScanRadius = 3000.0f;
	constexpr float kTouchDistance = 60.0f;  // actor radius plus a margin
	constexpr float kMaxHeight = 128.0f;

	struct SavedLayer
	{
		RE::NiPointer<RE::NiAVObject> object;
		RE::COL_LAYER layer;
	};

	struct Ghost
	{
		RE::ObjectRefHandle door;
		std::vector<SavedLayer> parts;
		Clock::time_point since;
	};

	std::vector<RE::ObjectRefHandle> g_openDoors;
	std::unordered_map<FormID, stuck::Tracker> g_trackers;  // actor
	std::unordered_map<FormID, Ghost> g_ghosts;             // door without collision
	Clock::time_point g_nextCheck;
	Clock::time_point g_nextScan;

	bool IsOpen(RE::TESObjectREFR& a_ref)
	{
		const auto state = RE::BGSOpenCloseForm::GetOpenState(&a_ref);
		return state == OpenState::kOpen || state == OpenState::kOpening;
	}

	// Is the position close to one of the moving door parts?
	bool Touches(RE::TESObjectREFR& a_door, const RE::NiPoint3& a_position)
	{
		const auto root = a_door.Get3D();
		if (!root) return false;
		for (const auto part : DoorSwing::AnimatedNodes(root)) {
			const auto& bound = part->worldBound;
			const float dx = bound.center.x - a_position.x;
			const float dy = bound.center.y - a_position.y;
			const float range = bound.radius + kTouchDistance;
			if (dx * dx + dy * dy <= range * range && std::fabs(bound.center.z - a_position.z) <= kMaxHeight + bound.radius) return true;
		}
		return false;
	}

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

	void MakePassable(RE::TESObjectREFR& a_door, Clock::time_point a_now)
	{
		const auto root = a_door.Get3D();
		if (!root) return;
		Ghost ghost{ a_door.GetHandle(), {}, a_now };
		for (const auto part : DoorSwing::AnimatedNodes(root)) CollectLayers(part, ghost.parts);
		if (ghost.parts.empty()) return;
		for (auto& part : ghost.parts) part.object->SetCollisionLayer(RE::COL_LAYER::kNonCollidable);
		SKSE::log::info("NPC stuck at door {:08X}: collision off ({} parts)", a_door.GetFormID(), ghost.parts.size());
		g_ghosts.emplace(a_door.GetFormID(), std::move(ghost));
	}

	void Restore(Ghost& a_ghost)
	{
		for (auto& part : a_ghost.parts) part.object->SetCollisionLayer(part.layer);
	}

	std::vector<RE::NiPointer<RE::Actor>> NearbyNPCs()
	{
		std::vector<RE::NiPointer<RE::Actor>> actors;
		if (const auto lists = RE::ProcessLists::GetSingleton()) {
			for (const auto& handle : lists->highActorHandles) {
				auto actor = handle.get();
				if (actor && !actor->IsPlayerRef() && actor->Get3D() && !actor->IsDead()) actors.push_back(std::move(actor));
			}
		}
		return actors;
	}

	// Collision returns once the doorway is clear, so nobody ends up inside the door.
	void UpdateGhosts(RE::PlayerCharacter& a_player, const std::vector<RE::NiPointer<RE::Actor>>& a_npcs, Clock::time_point a_now)
	{
		for (auto it = g_ghosts.begin(); it != g_ghosts.end();) {
			auto& ghost = it->second;
			const auto door = ghost.door.get();
			bool finished = !door || !door->Get3D();  // unloaded: new 3D has normal collision
			if (!finished) {
				const auto elapsed = a_now - ghost.since;
				const auto occupied = [&] {
					return Touches(*door, a_player.GetPosition()) ||
					       std::ranges::any_of(a_npcs, [&](const auto& a) { return Touches(*door, a->GetPosition()); });
				};
				finished = !IsOpen(*door) || elapsed >= kMaxDisabled || (elapsed >= kMinDisabled && !occupied());
			}
			if (finished) {
				Restore(ghost);
				it = g_ghosts.erase(it);
			} else {
				++it;
			}
		}
	}

	void Scan(RE::PlayerCharacter& a_player)
	{
		g_openDoors.clear();
		const auto tes = RE::TES::GetSingleton();
		if (!tes) return;
		tes->ForEachReferenceInRange(&a_player, kScanRadius, [](RE::TESObjectREFR* a_ref) {
			if (a_ref && DoorFilter::IsEligible(*a_ref) && a_ref->Get3D() && IsOpen(*a_ref)) {
				g_openDoors.push_back(a_ref->GetHandle());
			}
			return RE::BSContainer::ForEachResult::kContinue;
		});
	}

	bool IsTryingToMove(RE::Actor& a_actor)
	{
		const auto state = a_actor.AsActorState();
		return a_actor.IsMoving() || state->actorState1.movingForward || state->actorState1.movingBack ||
		       state->actorState1.movingLeft || state->actorState1.movingRight;
	}
}

namespace Unstuck
{
	void Tick(RE::PlayerCharacter& a_player)
	{
		const auto now = Clock::now();
		if (now < g_nextCheck) return;
		g_nextCheck = now + kCheckInterval;
		if (!a_player.Get3D()) return;

		if (now >= g_nextScan) {
			g_nextScan = now + kScanInterval;
			Scan(a_player);
		}
		if (g_openDoors.empty() && g_ghosts.empty()) {
			g_trackers.clear();
			return;
		}

		const auto npcs = NearbyNPCs();
		UpdateGhosts(a_player, npcs, now);

		for (const auto& actor : npcs) {
			const auto position = actor->GetPosition();
			RE::NiPointer<RE::TESObjectREFR> blocking;
			for (const auto& handle : g_openDoors) {
				auto door = handle.get();
				if (door && !g_ghosts.contains(door->GetFormID()) && IsOpen(*door) && Touches(*door, position)) {
					blocking = std::move(door);
					break;
				}
			}
			if (!blocking || actor->IsOnMount() || actor->IsInKillMove()) {
				g_trackers.erase(actor->GetFormID());
				continue;
			}
			if (g_trackers[actor->GetFormID()].Update(position.x, position.y, kCheckSeconds, IsTryingToMove(*actor))) {
				MakePassable(*blocking, now);
			}
		}
	}

	void Reset()
	{
		for (auto& [id, ghost] : g_ghosts) Restore(ghost);
		g_ghosts.clear();
		g_openDoors.clear();
		g_trackers.clear();
		g_nextCheck = {};
		g_nextScan = {};
	}
}
