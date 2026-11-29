// SPDX-FileCopyrightText: 2026 PCSX2 Dev Team
// SPDX-License-Identifier: GPL-3.0+

#pragma once

#include <algorithm>
#include <cstdint>
#include <optional>

// Coordinate transforms shared by cache transfers and shader constant setup.
// Pixels are in the legacy, full-atlas-scaled logical space until resolved here.
// Eye placement is translation plus compression, never just a larger scale.
namespace GSPackedStereo
{
enum class Axis : std::uint8_t
{
	None,
	Horizontal,
};

struct Rect
{
	float x, y, z, w;
};

struct PixelRect
{
	int x, y, z, w;
};

// Presentation crops are margins in atlas pixels, not a rectangle to split
// down its midpoint. Apply both margins independently inside each eye.
inline PixelRect CropEyePixels(PixelRect crop, int width, unsigned eye)
{
	const int origin = eye == 0 ? 0 : width / 2;
	const int eye_width = eye == 0 ? width / 2 : width - width / 2;
	const int left = std::clamp(crop.x, 0, std::max(eye_width - 1, 0));
	const int right = std::clamp(eye_width - (width - crop.z), left, eye_width);
	return {origin + left, crop.y, origin + right, crop.w};
}

// A native-resolution eye is an ordinary contiguous image inside the atlas.
// Read it directly instead of drawing a conversion pass before every download.
// Compressed or fractional-scale eyes must retain the resampling path.
inline std::optional<PixelRect> NativeReadPixels(PixelRect r, int width, int height,
	float eye_scale_x, float eye_scale_y, unsigned eye)
{
	if (eye > 1 || width < 2 || (width & 1) || eye_scale_x != 1.0f || eye_scale_y != 1.0f ||
		r.x < 0 || r.y < 0 || r.x >= r.z || r.y >= r.w || r.z > width / 2 || r.w > height)
		return std::nullopt;
	const int origin = static_cast<int>(eye) * (width / 2);
	return PixelRect{r.x + origin, r.y, r.z + origin, r.w};
}

inline Rect Pixels(Rect r, Axis axis, float width, float height, unsigned eye)
{
	if (axis == Axis::Horizontal)
	{
		r.x = r.x * 0.5f + eye * width * 0.5f;
		r.z = r.z * 0.5f + eye * width * 0.5f;
	}
	return r;
}

inline Rect UV(Rect r, Axis axis, unsigned eye)
{
	return Pixels(r, axis, 1.0f, 1.0f, eye);
}

inline Rect ClampUV(Rect r, Axis axis, float width, float height, unsigned eye)
{
	// Preserve orientation (including flipped source rectangles).
	const Rect bounds = UV({0, 0, 1, 1}, axis, eye);
	const float hx = 0.5f / std::max(width, 1.0f);
	const float hy = 0.5f / std::max(height, 1.0f);
	r.x = std::clamp(r.x, bounds.x + hx, std::max(bounds.x + hx, bounds.z - hx));
	r.z = std::clamp(r.z, bounds.x + hx, std::max(bounds.x + hx, bounds.z - hx));
	r.y = std::clamp(r.y, bounds.y + hy, std::max(bounds.y + hy, bounds.w - hy));
	r.w = std::clamp(r.w, bounds.y + hy, std::max(bounds.y + hy, bounds.w - hy));
	return r;
}
} // namespace GSPackedStereo
