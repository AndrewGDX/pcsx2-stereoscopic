// SPDX-License-Identifier: GPL-3.0+
#include "GS/Renderers/Common/GSPackedStereo.h"
#include "ImGui/StereoscopyInputCapture.h"
#include <gtest/gtest.h>

TEST(PackedStereo, EyeRectanglesPreserveFlipsAndStayInsideTheirEye)
{
	using namespace GSPackedStereo;
	for (unsigned eye = 0; eye < 2; eye++)
	{
		const auto uv = ClampUV(UV({1, 1, 0, 0}, Axis::Horizontal, eye), Axis::Horizontal, 1280, 448, eye);
		EXPECT_GT(uv.x, uv.z);
		EXPECT_GT(uv.y, uv.w);
		EXPECT_GT(uv.z, eye * 0.5f);
		EXPECT_LT(uv.x, (eye + 1) * 0.5f);
		const auto pixels = Pixels({0, 0, 1280, 448}, Axis::Horizontal, 1280, 448, eye);
		EXPECT_FLOAT_EQ(pixels.x, eye * 640);
		EXPECT_FLOAT_EQ(pixels.z, (eye + 1) * 640);
		EXPECT_FLOAT_EQ(pixels.w, 448);
	}
}

TEST(PackedStereo, MonoGeometryIsUnchanged)
{
	using namespace GSPackedStereo;
	const auto rect = Pixels({10, 20, 30, 40}, Axis::None, 640, 448, 1);
	EXPECT_FLOAT_EQ(rect.x, 10);
	EXPECT_FLOAT_EQ(rect.y, 20);
	EXPECT_FLOAT_EQ(rect.z, 30);
	EXPECT_FLOAT_EQ(rect.w, 40);
}

TEST(StereoDirectInput, HeldButtonsNeedReleaseAfterOverlayCloses)
{
	StereoscopyInputCapture capture;
	EXPECT_FALSE(capture.Observe(0, 96, 1, true, false, false).consume);
	EXPECT_TRUE(capture.Observe(0, 19, 1, true, false, true).began);
	EXPECT_TRUE(capture.Observe(0, 97, 1, true, true, false).consume);
	EXPECT_TRUE(capture.Observe(0, 96, 1, true, false, false).consume);
	EXPECT_FALSE(capture.Observe(0, 96, 0, true, false, false).consume);
	EXPECT_FALSE(capture.Observe(0, 96, 1, true, false, false).consume);
}

TEST(StereoDirectInput, AnalogMotionResumesWithoutExactZero)
{
	StereoscopyInputCapture capture;
	EXPECT_TRUE(capture.Observe(0, 110, 0.7f, false, false, true).consume);
	EXPECT_TRUE(capture.Observe(0, 97, 1, true, true, false).consume);
	EXPECT_FALSE(capture.Observe(0, 110, 0.2f, false, false, false).consume);
}

TEST(StereoDirectInput, VmResetDropsStaleCaptureAndInvalidInputIsConsumed)
{
	StereoscopyInputCapture capture;
	capture.Observe(0, 96, 1, true, true, true);
	capture.Reset();
	EXPECT_FALSE(capture.Observe(0, 96, 1, true, false, false).consume);
	EXPECT_TRUE(capture.Observe(8, 256, 1, true, false, false).consume);
}

TEST(StereoDirectInput, MenuOpeningAndClosingWithoutPadEventsStillCapturesHeldButtons)
{
	StereoscopyInputCapture capture;
	capture.Observe(0, 96, 1, true, false, false);
	EXPECT_TRUE(capture.SetOpen(true));
	EXPECT_FALSE(capture.SetOpen(false));
	EXPECT_TRUE(capture.Observe(0, 96, 1, true, false, false).consume);
	EXPECT_FALSE(capture.Observe(0, 96, 0, true, false, false).consume);
}
