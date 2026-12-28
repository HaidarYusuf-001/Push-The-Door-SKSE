#pragma once

namespace DoorSwing
{
	bool IsSwingDoor(RE::NiAVObject* a_root);  // has an animated "Open" sequence
	void OnPostLoadGame();
	void Install();         // install hooks
	void RegisterSaving();  // register the SKSE co-save
}
