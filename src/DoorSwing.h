#pragma once

namespace DoorSwing
{
	bool IsSwingDoor(RE::NiAVObject* a_root);  // has an animated "Open" sequence
	void OnPostLoadGame();
	std::vector<RE::NiAVObject*> AnimatedNodes(RE::NiAVObject* a_root);  // moving parts of a door
	void Install();         // install hooks
	void RegisterSaving();  // register the SKSE co-save
}
