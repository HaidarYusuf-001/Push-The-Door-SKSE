#pragma once
// Pure matching logic with no game dependencies, so it can be unit tested on its own.
#include <algorithm>
#include <charconv>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace exclusion
{
	// Lower case without spaces, '_' and '-', so "Display Case" matches "display_case01.nif".
	// Only ASCII is changed; UTF-8 bytes of translated names are kept as they are.
	inline std::string Normalize(std::string_view a_text)
	{
		std::string out;
		out.reserve(a_text.size());
		for (char c : a_text) {
			if (c == ' ' || c == '_' || c == '-' || c == '\t') continue;
			out.push_back(c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c);
		}
		return out;
	}

	inline std::vector<std::string_view> Split(std::string_view a_list)
	{
		std::vector<std::string_view> out;
		while (!a_list.empty()) {
			const auto comma = a_list.find(',');
			auto item = a_list.substr(0, comma);
			a_list.remove_prefix(comma == std::string_view::npos ? a_list.size() : comma + 1);
			while (!item.empty() && (item.front() == ' ' || item.front() == '\t')) item.remove_prefix(1);
			while (!item.empty() && (item.back() == ' ' || item.back() == '\t')) item.remove_suffix(1);
			if (!item.empty()) out.push_back(item);
		}
		return out;
	}

	inline std::vector<std::string> Keywords(std::string_view a_list)
	{
		std::vector<std::string> out;
		for (const auto item : Split(a_list)) {
			if (auto word = Normalize(item); !word.empty()) out.push_back(std::move(word));
		}
		return out;
	}

	inline bool Contains(const std::vector<std::string>& a_keywords, std::string_view a_text)
	{
		const auto text = Normalize(a_text);
		return std::ranges::any_of(a_keywords, [&](const auto& k) { return text.find(k) != std::string::npos; });
	}

	// One "Plugin.esp|0x1234" entry. id is the FormID without the load order digits.
	struct FormEntry
	{
		std::string plugin;  // normalized
		std::uint32_t id{};
	};

	inline std::vector<FormEntry> Forms(std::string_view a_list)
	{
		std::vector<FormEntry> out;
		for (const auto item : Split(a_list)) {
			const auto bar = item.find('|');
			if (bar == std::string_view::npos) continue;
			auto plugin = Normalize(item.substr(0, bar));
			auto hex = item.substr(bar + 1);
			while (!hex.empty() && hex.front() == ' ') hex.remove_prefix(1);
			if (hex.starts_with("0x") || hex.starts_with("0X")) hex.remove_prefix(2);
			std::uint32_t id{};
			const auto [end, error] = std::from_chars(hex.data(), hex.data() + hex.size(), id, 16);
			if (plugin.empty() || error != std::errc{} || end != hex.data() + hex.size()) continue;
			id &= (id >> 24) == 0xFE ? 0xFFFu : 0xFFFFFFu;  // accept a full FormID copied from the console
			out.push_back({ std::move(plugin), id });
		}
		return out;
	}

	inline bool HasForm(const std::vector<FormEntry>& a_forms, std::string_view a_plugin, std::uint32_t a_id)
	{
		const auto plugin = Normalize(a_plugin);
		return std::ranges::any_of(a_forms, [&](const auto& f) { return f.id == a_id && f.plugin == plugin; });
	}

	// A height of 0 means the plugin has no object bounds: unknown, so not treated as small.
	inline bool TooSmall(float a_height, int a_minHeight) { return a_height > 0.0f && a_height < static_cast<float>(a_minHeight); }
}
