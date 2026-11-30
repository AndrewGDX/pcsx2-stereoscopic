// SPDX-FileCopyrightText: 2026 PCSX2 Dev Team
// SPDX-License-Identifier: GPL-3.0+
#pragma once
#include <vector>
#include <cstdint>
#include <optional>

namespace DisplayXRPolicy
{
	struct WindowGeometry
	{
		int x = 0, y = 0, width = 0, height = 0, display = 0;
		bool operator==(const WindowGeometry&) const = default;
	};

	class WindowBinding
	{
	public:
		template <typename Bind>
		bool Update(const WindowGeometry& next, Bind&& bind)
		{
			if (geometry && *geometry == next)
				return true;
			if (!bind())
				return false;
			geometry = next;
			return true;
		}
		void Reset() { geometry.reset(); }

	private:
		std::optional<WindowGeometry> geometry;
	};

	inline constexpr int Mode = 5;
	inline bool RenderStereo(bool runtime, bool graphics) { return runtime && graphics; }
	inline bool Weave(bool render_stereo, bool foreground, bool gameplay, bool camera, bool geometry)
	{
		return render_stereo && foreground && gameplay && camera && geometry;
	}
	inline bool MatchesSurface(int view_width, int view_height, int image_width, int image_height)
	{
		return image_width >= 2 && image_height > 0 && view_width == image_width && view_height == image_height;
	}
	inline bool OutputMatches(int width, int height, unsigned reported_width, unsigned reported_height,
		int imported_width, int imported_height)
	{
		return MatchesSurface(width, height, imported_width, imported_height) &&
			reported_width == static_cast<unsigned>(width) && reported_height == static_cast<unsigned>(height);
	}
	inline bool CanApplyProbe(uint64_t probe_generation, uint64_t current_generation, bool foreground, bool eligible, bool installed)
	{
		return probe_generation == current_generation && foreground && eligible && installed;
	}
	inline std::vector<int> ModeChoices(bool runtime, int selected)
	{
		return runtime || selected == Mode ? std::vector<int>{Mode, 0, 1, 2, 3, 4} : std::vector<int>{0, 1, 2, 3, 4};
	}
} // namespace DisplayXRPolicy
