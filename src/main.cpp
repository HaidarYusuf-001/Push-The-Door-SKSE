#include "AutoOpen.h"
#include "DoorExclusion.h"
#include "DoorSwing.h"
#include "Passable.h"
#include "Settings.h"
#include "Unstuck.h"

Settings g_settings;

namespace
{
	// One per-frame hook, shared by the features that need it.
	struct PlayerUpdateHook
	{
		static void thunk(RE::PlayerCharacter* a_this, float a_delta)
		{
			func(a_this, a_delta);
			Passable::Tick(*a_this, a_delta);
			if (g_settings.autoOpen) AutoOpen::Tick(*a_this);
			if (g_settings.unstuckNPCs) Unstuck::Tick(*a_this);
		}
		static inline REL::Relocation<decltype(thunk)> func;
		static constexpr std::size_t idx = 0xAD;
	};

	// SKSE keeps one listener per sender for each plugin, so all messages go through here.
	void OnMessage(SKSE::MessagingInterface::Message* a_message)
	{
		switch (a_message->type) {
		case SKSE::MessagingInterface::kPreLoadGame:
		case SKSE::MessagingInterface::kNewGame:
			AutoOpen::Reset();
			Unstuck::Reset();
			Passable::Reset();
			break;
		case SKSE::MessagingInterface::kPostLoadGame:
			if (g_settings.enabled) DoorSwing::OnPostLoadGame();
			break;
		}
	}
}

SKSE_PLUGIN_LOAD(const SKSE::LoadInterface* a_skse)
{
	SKSE::Init(a_skse);  // also sets up logging
	g_settings.Load();
	DoorExclusion::Configure(g_settings);
	SKSE::log::info("Runtime {}, direction={}, npc={}, loadDoors={}, autoOpen={}, unstuck={}, preventBlockedPush={}, noCollisionPull={}", REL::Module::get().version().string(),
		g_settings.enabled, g_settings.affectNPCs, g_settings.affectLoadDoors, g_settings.autoOpen,
		g_settings.unstuckNPCs, g_settings.preventBlockedPush, g_settings.noCollisionWhilePulling);

	if (g_settings.enabled) {
		DoorSwing::Install();
		DoorSwing::RegisterSaving();
	}
	if (g_settings.autoOpen || g_settings.unstuckNPCs || (g_settings.enabled && g_settings.noCollisionWhilePulling)) {
		REL::Relocation<std::uintptr_t> vtable{ RE::VTABLE_PlayerCharacter[0] };
		PlayerUpdateHook::func = vtable.write_vfunc(PlayerUpdateHook::idx, PlayerUpdateHook::thunk);
	}
	SKSE::GetMessagingInterface()->RegisterListener(OnMessage);
	return true;
}
