#include "AutoOpen.h"
#include "DoorSwing.h"
#include "Settings.h"

Settings g_settings;

namespace
{
	// SKSE keeps one listener per sender for each plugin, so all messages go through here.
	void OnMessage(SKSE::MessagingInterface::Message* a_message)
	{
		switch (a_message->type) {
		case SKSE::MessagingInterface::kPreLoadGame:
		case SKSE::MessagingInterface::kNewGame:
			AutoOpen::Reset();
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
	SKSE::log::info("Runtime {}, direction={}, npc={}, loadDoors={}, autoOpen={}", REL::Module::get().version().string(),
		g_settings.enabled, g_settings.affectNPCs, g_settings.affectLoadDoors, g_settings.autoOpen);

	if (g_settings.enabled) {
		DoorSwing::Install();
		DoorSwing::RegisterSaving();
	}
	if (g_settings.autoOpen) AutoOpen::Install();
	SKSE::GetMessagingInterface()->RegisterListener(OnMessage);
	return true;
}
