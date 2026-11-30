// SPDX-License-Identifier: GPL-3.0+
#include "ImGui/StereoscopyDrawing.h"
#include "imgui_internal.h"
#include "imgui_freetype.h"
#include <gtest/gtest.h>
#include <cmath>
#include <vector>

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

TEST(StereoOverlayDrawing, MetaCopiesCompleteOverlayIntoBothEyesWithoutChangingSource)
{
	ImDrawListSharedData shared;
	shared.CurveTessellationTol = 1.25f;
	shared.SetCircleTessellationMaxError(0.3f);
	ImDrawList draw(&shared);
	draw._ResetForNewFrame();
	draw.PushClipRect(ImVec2(10, 20), ImVec2(1270, 700));
	draw.AddRectFilled(ImVec2(30, 40), ImVec2(300, 200), IM_COL32(10, 20, 30, 255));
	std::vector<ImDrawVert> left(draw.VtxBuffer.Size), right(draw.VtxBuffer.Size);
	StereoscopyDrawing::CopyEyeVertices(left.data(), draw.VtxBuffer.Data, draw.VtxBuffer.Size, 0);
	StereoscopyDrawing::CopyEyeVertices(right.data(), draw.VtxBuffer.Data, draw.VtxBuffer.Size, 1280);
	for (int i = 0; i < draw.VtxBuffer.Size; i++)
	{
		EXPECT_FLOAT_EQ(left[i].pos.x, draw.VtxBuffer[i].pos.x);
		EXPECT_FLOAT_EQ(right[i].pos.x - 1280, left[i].pos.x);
		EXPECT_FLOAT_EQ(right[i].pos.y, left[i].pos.y);
		EXPECT_FLOAT_EQ(right[i].uv.x, left[i].uv.x);
		EXPECT_FLOAT_EQ(right[i].uv.y, left[i].uv.y);
		EXPECT_EQ(right[i].col, left[i].col);
	}
	const auto clip = StereoscopyDrawing::EyeClip(draw.CmdBuffer[0].ClipRect, 1280);
	EXPECT_FLOAT_EQ(clip.x, 1290);
	EXPECT_FLOAT_EQ(clip.y, 20);
	EXPECT_FLOAT_EQ(clip.z, 2550);
	EXPECT_FLOAT_EQ(clip.w, 700);
	draw.PopClipRect();
}

#if IMGUI_VERSION_NUM < 19280 && !defined(NDEBUG)
TEST(StereoOverlayDrawing, OriginalFiveArgumentCallReproducesTheAndroidCrash)
{
	EXPECT_DEATH({
		ImDrawList draw(nullptr);
		draw.AddRect(ImVec2(0, 0), ImVec2(22, 22), IM_COL32_WHITE, 2.0f, 2.0f); }, "Misuse of legacy hardcoded ImDrawCornerFlags");
}
#endif
