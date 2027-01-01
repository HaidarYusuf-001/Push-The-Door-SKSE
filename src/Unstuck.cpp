#include "Unstuck.h"

#include "DoorFilter.h"
#include "Passable.h"
#include "StuckMath.h"

// Detects NPCs that keep walking into an open door leaf; Passable then opens the way for a while.
// Everything runs on the main thread, so no lock is needed.
namespace
{
	using Clock = std::chrono::steady_clock;
	using RE::FormID;
	using OpenState = RE::BGSOpenCloseForm::OPEN_STATE;

	constexpr auto kCheckInterval = 250ms;
	constexpr auto kScanInterval = 1s;
	constexpr float kCheckSeconds = 0.25f;
	constexpr float kScanRadius = 3000.0f;
	std::vector<RE::ObjectRefHandle> g_openDoors;
	std::unordered_map<FormID, stuck::Tracker> g_trackers;  // actor
	Clock::time_point g_nextCheck;
	Clock::time_point g_nextScan;

	bool IsOpen(RE::TESObjectREFR& a_ref)
	{
		const auto state = RE::BGSOpenCloseForm::GetOpenState(&a_ref);
		return state == OpenState::kOpen || state == OpenState::kOpening;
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
		if (g_openDoors.empty()) {
			g_trackers.clear();
			return;
		}

		const auto npcs = NearbyNPCs();

		for (const auto& actor : npcs) {
			const auto position = actor->GetPosition();
			RE::NiPointer<RE::TESObjectREFR> blocking;
			for (const auto& handle : g_openDoors) {
				auto door = handle.get();
				if (door && !Passable::IsActive(door->GetFormID()) && IsOpen(*door) && Passable::Touches(*door, position)) {
					blocking = std::move(door);
					break;
				}
			}
			if (!blocking || actor->IsOnMount() || actor->IsInKillMove()) {
				g_trackers.erase(actor->GetFormID());
				continue;
			}
			if (g_trackers[actor->GetFormID()].Update(position.x, position.y, kCheckSeconds, IsTryingToMove(*actor))) {
				Passable::Start(*blocking, Passable::Reason::kStuckNPC);
			}
		}
	}

	void Reset()
	{
		g_openDoors.clear();
		g_trackers.clear();
		g_nextCheck = {};
		g_nextScan = {};
	}
}
