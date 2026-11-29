// SPDX-License-Identifier: GPL-3.0+
#pragma once

#include "imgui.h"

namespace StereoscopyDrawing
{
	// Android and desktop currently ship different ImGui drawing APIs. Passing
	// thickness as flags on Android asserts as soon as a checkbox is displayed.
	inline void AddRect(ImDrawList* draw, ImVec2 min, ImVec2 max, ImU32 color, float rounding, float thickness)
	{
#if IMGUI_VERSION_NUM < 19280
		draw->AddRect(min, max, color, rounding, ImDrawFlags_None, thickness);
#else
		draw->AddRect(min, max, color, rounding, thickness, ImDrawFlags_None);
#endif
	}
} // namespace StereoscopyDrawing
