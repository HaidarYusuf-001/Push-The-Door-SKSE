#include "DoorExclusion.h"

#include "ExclusionMatch.h"
#include "Settings.h"

namespace
{
	// Written once before any hook is installed, read only afterwards: no lock is needed.
	std::vector<std::string> g_exclude;
	std::vector<std::string> g_include;
	std::vector<exclusion::FormEntry> g_excludeForms;
	int g_minHeight{};
	bool g_requireNavmesh{};
	bool g_log{};

	std::string_view Text(const char* a_text) { return a_text ? a_text : ""; }

	// Everything that can identify a door. Editor IDs are usually empty unless a mod such as
	// powerofthree's Tweaks keeps them in memory.
	std::array<std::string_view, 5> Texts(RE::TESObjectREFR& a_ref, const RE::TESObjectDOOR& a_door)
	{
		return { Text(a_ref.GetDisplayFullName()), Text(a_door.GetFullName()), Text(a_door.GetModel()),
			Text(a_door.GetFormEditorID()), Text(a_ref.GetFormEditorID()) };
	}

	bool Listed(const RE::TESForm& a_form)
	{
		const auto file = a_form.GetFile(0);
		return file && exclusion::HasForm(g_excludeForms, file->GetFilename(), a_form.GetLocalFormID());
	}

	float Height(RE::TESObjectREFR& a_ref, const RE::TESObjectDOOR& a_door)
	{
		return static_cast<float>(a_door.boundData.boundMax.z - a_door.boundData.boundMin.z) * a_ref.GetScale();
	}

	// nullptr when the door is not excluded, otherwise why it is.
	const char* Reason(RE::TESObjectREFR& a_ref)
	{
		const auto base = a_ref.GetBaseObject();
		const auto door = base ? base->As<RE::TESObjectDOOR>() : nullptr;
		if (!door) return nullptr;

		// The user's lists come first: forms, then "always push" keywords.
		if (Listed(a_ref) || Listed(*door)) return "sExcludeForms";
		const auto texts = Texts(a_ref, *door);
		const auto matches = [&](const auto& a_keywords) {
			return std::ranges::any_of(texts, [&](auto text) { return exclusion::Contains(a_keywords, text); });
		};
		if (matches(g_include)) return nullptr;
		if (matches(g_exclude)) return "keyword";
		if (exclusion::TooSmall(Height(a_ref, *door), g_minHeight)) return "too small";
		if (g_requireNavmesh && !a_ref.extraList.HasType<RE::ExtraNavMeshPortal>()) return "no navmesh link";
		return nullptr;
	}
}

namespace DoorExclusion
{
	void Configure(const Settings& a_settings)
	{
		g_exclude = exclusion::Keywords(a_settings.excludeKeywords);
		g_include = exclusion::Keywords(a_settings.includeKeywords);
		g_excludeForms = exclusion::Forms(a_settings.excludeForms);
		g_minHeight = a_settings.minDoorHeight;
		g_requireNavmesh = a_settings.requireNavmeshLink;
		g_log = a_settings.logDoors;
	}

	bool IsExcluded(RE::TESObjectREFR& a_ref) { return Reason(a_ref) != nullptr; }

	void Log(RE::TESObjectREFR& a_ref)
	{
		if (!g_log) return;
		const auto base = a_ref.GetBaseObject();
		const auto door = base ? base->As<RE::TESObjectDOOR>() : nullptr;
		if (!door) return;
		const auto file = door->GetFile(0);
		const auto reason = Reason(a_ref);
		SKSE::log::info("Door ref={:08X} form={}|0x{:X} name=\"{}\" model=\"{}\" height={:.0f} navmesh={} -> {}",
			a_ref.GetFormID(), file ? file->GetFilename() : "?", door->GetLocalFormID(), Text(a_ref.GetDisplayFullName()),
			Text(door->GetModel()), Height(a_ref, *door), a_ref.extraList.HasType<RE::ExtraNavMeshPortal>(),
			reason ? reason : "not excluded");
	}
}
