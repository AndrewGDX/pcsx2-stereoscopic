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

TEST(PackedStereo, NativeReadSelectsOneCompleteEyeWithoutResampling)
{
	for (unsigned eye = 0; eye < 2; eye++)
	{
		const auto full = GSPackedStereo::NativeReadPixels({0, 0, 640, 448}, 1280, 448, 1, 1, eye);
		ASSERT_TRUE(full);
		EXPECT_EQ(full->x, eye * 640);
		EXPECT_EQ(full->z, (eye + 1) * 640);
		EXPECT_EQ(full->w, 448);
		const auto cropped = GSPackedStereo::NativeReadPixels({17, 23, 36, 45}, 1280, 448, 1, 1, eye);
		ASSERT_TRUE(cropped);
		EXPECT_EQ(cropped->x, 17 + eye * 640);
		EXPECT_EQ(cropped->z - cropped->x, 19);
		EXPECT_EQ(cropped->y, 23);
	}
}

TEST(PackedStereo, PresentationCropsBothMarginsInsideEachEye)
{
	using namespace GSPackedStereo;
	const auto left = CropEyePixels({20, 7, 1268, 441}, 1280, 0);
	const auto right = CropEyePixels({20, 7, 1268, 441}, 1280, 1);
	EXPECT_EQ(left.x, 20);
	EXPECT_EQ(left.z, 628);
	EXPECT_EQ(right.x, 660);
	EXPECT_EQ(right.z, 1268);
	EXPECT_EQ(left.y, right.y);
	EXPECT_EQ(left.w, right.w);
	// A one-column difference in an odd-sized post-processing output belongs
	// to the second eye; cropping must never expose pixels from the other eye.
	EXPECT_EQ(CropEyePixels({0, 0, 1281, 448}, 1281, 0).z, 640);
	EXPECT_EQ(CropEyePixels({0, 0, 1281, 448}, 1281, 1).x, 640);
	EXPECT_EQ(CropEyePixels({0, 0, 1281, 448}, 1281, 1).z, 1281);
}

TEST(PackedStereo, NativeReadRejectsScalingCompressionAndInvalidBounds)
{
	using namespace GSPackedStereo;
	for (float scale : {0.25f, 0.5f, 0.75f, 1.25f, 2.0f, 6.0f})
	{
		EXPECT_FALSE(NativeReadPixels({0, 0, 640, 448}, 1280, 448, scale, 1, 0));
		EXPECT_FALSE(NativeReadPixels({0, 0, 640, 448}, 1280, 448, 1, scale, 0));
	}
	EXPECT_FALSE(NativeReadPixels({0, 0, 640, 448}, 1279, 448, 1, 1, 0));
	EXPECT_FALSE(NativeReadPixels({0, 0, 641, 448}, 1280, 448, 1, 1, 0));
	EXPECT_FALSE(NativeReadPixels({0, 0, 640, 449}, 1280, 448, 1, 1, 0));
	EXPECT_FALSE(NativeReadPixels({-1, 0, 640, 448}, 1280, 448, 1, 1, 0));
	EXPECT_FALSE(NativeReadPixels({0, 0, 640, 448}, 1280, 448, 1, 1, 2));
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
