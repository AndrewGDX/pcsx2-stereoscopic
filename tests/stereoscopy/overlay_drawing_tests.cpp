// SPDX-License-Identifier: GPL-3.0+
#include "ImGui/StereoscopyDrawing.h"
#include "imgui_internal.h"
#include "imgui_freetype.h"
#include <gtest/gtest.h>
#include <cmath>

// These tests exercise the real draw-list implementation without a renderer,
// font atlas, or platform backend. No font loading is involved.
namespace ImGuiFreeType
{
	const ImFontLoader* GetFontLoader() { return nullptr; }
} // namespace ImGuiFreeType

TEST(StereoOverlayDrawing, CheckboxFramesSurviveAndroidAndDesktopScales)
{
	ImDrawListSharedData shared;
	shared.CurveTessellationTol = 1.25f;
	shared.SetCircleTessellationMaxError(0.3f);
	for (float scale : {0.25f, 0.5f, 0.75f, 1.0f, 1.5f, 2.0f, 3.0f})
	{
		SCOPED_TRACE(scale);
		ImDrawList draw(&shared);
		draw._ResetForNewFrame();
		StereoscopyDrawing::AddRect(&draw, ImVec2(10, 10), ImVec2(10 + 22 * scale, 10 + 22 * scale),
			IM_COL32_WHITE, 2 * scale, 2 * scale);
		ASSERT_GT(draw.VtxBuffer.Size, 0);
		ASSERT_GT(draw.IdxBuffer.Size, 0);
		for (const ImDrawVert& v : draw.VtxBuffer)
		{
			EXPECT_TRUE(std::isfinite(v.pos.x));
			EXPECT_TRUE(std::isfinite(v.pos.y));
			EXPECT_GE(v.pos.x, 10 - 2 * scale);
			EXPECT_LE(v.pos.x, 10 + 24 * scale);
		}
		for (ImDrawIdx index : draw.IdxBuffer)
			EXPECT_LT(index, draw.VtxBuffer.Size);
	}
}

#if IMGUI_VERSION_NUM < 19280 && !defined(NDEBUG)
TEST(StereoOverlayDrawing, OriginalFiveArgumentCallReproducesTheAndroidCrash)
{
	EXPECT_DEATH({
		ImDrawList draw(nullptr);
		draw.AddRect(ImVec2(0, 0), ImVec2(22, 22), IM_COL32_WHITE, 2.0f, 2.0f); }, "Misuse of legacy hardcoded ImDrawCornerFlags");
}
#endif
