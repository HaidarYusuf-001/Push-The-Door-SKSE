// Door exclusion matching test.
#include "ExclusionMatch.h"
#include <cstdio>

int main()
{
	using namespace exclusion;
	const auto words = Keywords("cabinet, wardrobe,display case,, ");
	const auto forms = Forms("LegacyoftheDragonborn.esm|0x1A2B, Light.esl|FE012ABC, broken, x.esp|zz");

	const bool checks[] = {
		words.size() == 3,
		Contains(words, "Display Cabinet"),
		Contains(words, "furniture\\noble\\NobleWardrobe01.nif"),
		Contains(words, "DLC\\display_case01.nif"),
		!Contains(words, "Display Room"),
		!Contains(words, "Safehouse Door"),
		!Contains(words, ""),
		!Contains(Keywords(""), "Cabinet"),
		forms.size() == 2,
		HasForm(forms, "legacyofthedragonborn.ESM", 0x1A2B),
		HasForm(forms, "Light.esl", 0xABC),
		!HasForm(forms, "Skyrim.esm", 0x1A2B),
		TooSmall(64.0f, 96),
		!TooSmall(160.0f, 96),
		!TooSmall(0.0f, 96),
		!TooSmall(64.0f, 0),
	};
	int fail = 0, total = 0;
	for (const bool ok : checks) {
		if (!ok) std::printf("check %d failed\n", total);
		fail += !ok;
		++total;
	}
	std::printf("%d/%d passed\n", total - fail, total);
	return fail ? 1 : 0;
}
