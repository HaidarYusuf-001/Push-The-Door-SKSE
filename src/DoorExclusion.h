#pragma once

struct Settings;

// Doors that must keep their vanilla direction and never auto open (cabinets, wardrobes, ...).
namespace DoorExclusion
{
	void Configure(const Settings& a_settings);  // once, at plugin load
	bool IsExcluded(RE::TESObjectREFR& a_ref);
	void Log(RE::TESObjectREFR& a_ref);  // one diagnostic line per activation, if bLogDoors=1
}
