#include "AutoOpen.h"

#include "ApproachMath.h"
#include "DoorSwing.h"
#include "Settings.h"

extern Settings g_settings;

// Everything here runs on the main thread (PlayerCharacter::Update), so no lock is needed.
// Nothing is saved: the feature has no persistent state.
namespace
{
	using Clock = std::chrono::steady_clock;
	using RE::FormID;
	using OpenState = RE::BGSOpenCloseForm::OPEN_STATE;

	constexpr auto kCheckInterval = 100ms;
	constexpr auto kScanInterval = 500ms;
	constexpr auto kDoorCooldown = 2s;
	constexpr float kScanRadius = 3000.0f;  // NPC doors are only handled near the player
	constexpr float kReleaseFactor = 1.5f;

	struct Candidate
	{
		RE::ObjectRefHandle handle;
		bool swings{ false };
	};

	std::vector<Candidate> g_doors;
	std::unordered_map<FormID, RE::NiPoint3> g_lastPos;       // actor -> position at last check
	std::unordered_set<std::uint64_t> g_latched;              // (door, actor) pairs waiting for the actor to leave
	std::unordered_map<FormID, Clock::time_point> g_cooldown;  // door -> earliest next auto open
	Clock::time_point g_nextCheck;
	Clock::time_point g_nextScan;

	std::uint64_t Key(FormID a_door, FormID a_actor) { return (static_cast<std::uint64_t>(a_door) << 32) | a_actor; }

	// Doors we are allowed to open. Load, locked, blocked and special doors are never touched.
	bool IsEligible(RE::TESObjectREFR& a_ref)
	{
		const auto base = a_ref.GetBaseObject();
		const auto door = base ? base->As<RE::TESObjectDOOR>() : nullptr;
		if (!door) return false;
		using Flag = RE::TESObjectDOOR::Flag;
		if (door->flags.any(Flag::kAutomatic) || door->flags.any(Flag::kHidden) || door->flags.any(Flag::kSliding)) return false;
		if (a_ref.IsDisabled() || a_ref.IsDeleted() || a_ref.IsMarkedForDeletion()) return false;
		if (a_ref.extraList.HasType<RE::ExtraTeleport>()) return false;
		return !a_ref.IsActivationBlocked();
	}

	void Scan(RE::PlayerCharacter& a_player)
	{
		g_doors.clear();
		auto tes = RE::TES::GetSingleton();
		if (!tes) return;
		tes->ForEachReferenceInRange(&a_player, kScanRadius, [](RE::TESObjectREFR* a_ref) {
			if (a_ref && IsEligible(*a_ref)) {
				if (auto root = a_ref->Get3D()) {
					g_doors.push_back({ a_ref->GetHandle(), DoorSwing::IsSwingDoor(root) });
				}
			}
			return RE::BSContainer::ForEachResult::kContinue;
		});
	}

	bool PlayerCanTrigger(RE::PlayerCharacter& a_player)
	{
		const auto controls = RE::ControlMap::GetSingleton();
		if (!controls || !controls->IsActivateControlsEnabled()) return false;  // scripted scenes
		return g_settings.autoOpenWhileSneaking || !a_player.IsSneaking();
	}

	void CheckActor(RE::Actor& a_actor, bool a_canTrigger, Clock::time_point a_now)
	{
		const auto actorID = a_actor.GetFormID();
		const auto position = a_actor.GetPosition();
		const auto previous = g_lastPos.find(actorID);
		const bool known = previous != g_lastPos.end();
		const auto step = known ? position - previous->second : RE::NiPoint3{};
		g_lastPos[actorID] = position;

		if (a_actor.IsDead() || a_actor.IsOnMount() || a_actor.IsInKillMove()) a_canTrigger = false;

		for (const auto& candidate : g_doors) {
			if (!candidate.swings) continue;
			const auto ref = candidate.handle.get();
			if (!ref) continue;
			const auto root = ref->Get3D();
			if (!root) continue;

			const auto doorID = ref->GetFormID();
			const auto center = root->worldBound.center;
			const float toX = center.x - position.x;
			const float toY = center.y - position.y;
			const float release = g_settings.autoOpenDistance * kReleaseFactor;
			const bool nearby = toX * toX + toY * toY < release * release;
			const auto key = Key(doorID, actorID);

			if (!nearby) {
				g_latched.erase(key);
				continue;
			}
			// An open door latches everyone nearby, so closing it by hand does not reopen it at once.
			const auto state = RE::BGSOpenCloseForm::GetOpenState(ref.get());
			if (state != OpenState::kClosed) {
				g_latched.insert(key);
				continue;
			}
			if (!a_canTrigger || !known || g_latched.contains(key) || ref->IsLocked()) continue;
			if (!IsEligible(*ref)) continue;
			if (const auto it = g_cooldown.find(doorID); it != g_cooldown.end() && a_now < it->second) continue;
			if (!approach::IsApproaching(step.x, step.y, toX, toY, center.z - position.z, g_settings.autoOpenDistance)) continue;

			// Cooldown first: a second activation would close the door again.
			g_cooldown[doorID] = a_now + kDoorCooldown;
			g_latched.insert(key);
			// A normal activation, so other mods and our direction hook see it.
			ref->ActivateRef(&a_actor, 0, nullptr, 1, false);
		}
	}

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
		if (g_doors.empty()) {
			g_lastPos.clear();
			g_latched.clear();
			return;
		}

		CheckActor(a_player, PlayerCanTrigger(a_player), now);

		if (!g_settings.autoOpenNPCs) return;
		auto lists = RE::ProcessLists::GetSingleton();
		if (!lists) return;
		// Copy the handles: activating a door may change the engine's list.
		const std::vector<RE::ActorHandle> handles(lists->highActorHandles.begin(), lists->highActorHandles.end());
		for (const auto& handle : handles) {
			const auto actor = handle.get();
			if (actor && actor->Get3D()) CheckActor(*actor, true, now);
		}
	}

	struct PlayerUpdateHook
	{
		static void thunk(RE::PlayerCharacter* a_this, float a_delta)
		{
			func(a_this, a_delta);
			Tick(*a_this);
		}
		static inline REL::Relocation<decltype(thunk)> func;
		static constexpr std::size_t idx = 0xAD;
	};
}

namespace AutoOpen
{
	void Install()
	{
		REL::Relocation<std::uintptr_t> vtable{ RE::VTABLE_PlayerCharacter[0] };
		PlayerUpdateHook::func = vtable.write_vfunc(PlayerUpdateHook::idx, PlayerUpdateHook::thunk);
		SKSE::log::info("Auto open hook installed");
	}

	void Reset()
	{
		g_doors.clear();
		g_lastPos.clear();
		g_latched.clear();
		g_cooldown.clear();
		g_nextCheck = {};
		g_nextScan = {};
	}
}
