// SPDX-License-Identifier: GPL-3.0+
#pragma once

#include <vector>

namespace StereoOutputPolicy
{
	inline constexpr int DisplayXR = 5;
	inline constexpr int Meta = 6;
	inline std::vector<int> ModeChoices(bool displayxr, bool meta, int selected)
	{
		std::vector<int> modes;
		if (meta || selected == Meta)
			modes.push_back(Meta);
		if (displayxr || selected == DisplayXR)
			modes.push_back(DisplayXR);
		modes.insert(modes.end(), {0, 1, 2, 3, 4});
		return modes;
	}
}
