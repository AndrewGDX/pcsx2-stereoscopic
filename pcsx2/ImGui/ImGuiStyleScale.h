// SPDX-License-Identifier: GPL-3.0+
#pragma once

#include "imgui.h"
#include <algorithm>

namespace ImGuiManager
{
	// Android computes surface_scale from the longest buffer edge. A packed
	// surface is twice as wide as the panel the user actually sees.
	inline float MetaPanelScale(float scale, int width, int height)
	{
		return width > height && width > 0 ? scale * std::max(width / 2, height) / width : scale;
	}

	inline void ScaleStyle(ImGuiStyle& style, float scale)
	{
		style.WindowMinSize = ImVec2(1.0f, 1.0f);
		style.ScaleAllSizes(scale);
		// ScaleAllSizes truncates fractional pixels. NewFrame requires at least
		// one pixel even in a small Quest panel with the default 65% OSD.
		style.WindowMinSize.x = std::max(1.0f, style.WindowMinSize.x);
		style.WindowMinSize.y = std::max(1.0f, style.WindowMinSize.y);
	}
} // namespace ImGuiManager
