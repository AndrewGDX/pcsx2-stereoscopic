// SPDX-License-Identifier: GPL-3.0+
#pragma once

#include "imgui.h"
#include <cstring>

namespace StereoscopyDrawing
{
	// ImGui lays out Meta UI once in logical per-eye pixels. Both GPU backends
	// copy it to each eye without changing the source draw lists or indices.
	inline void CopyEyeVertices(ImDrawVert* dst, const ImDrawVert* src, int count, float offset)
	{
		std::memcpy(dst, src, sizeof(ImDrawVert) * count);
		if (offset != 0.0f)
		{
			for (int i = 0; i < count; i++)
				dst[i].pos.x += offset;
		}
	}

	inline ImVec4 EyeClip(const ImVec4& clip, float offset)
	{
		return ImVec4(clip.x + offset, clip.y, clip.z + offset, clip.w);
	}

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
