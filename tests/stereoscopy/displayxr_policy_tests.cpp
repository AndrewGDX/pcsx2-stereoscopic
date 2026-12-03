// SPDX-License-Identifier: GPL-3.0+
#include "GS/DisplayXRPolicy.h"
#include <gtest/gtest.h>

TEST(DisplayXR, WindowBindingSkipsUnchangedFramesAndRebindsEveryGeometryField)
{
	DisplayXRPolicy::WindowBinding binding;
	DisplayXRPolicy::WindowGeometry geometry{0, 0, 2560, 1600, 0};
	int calls = 0;
	const auto bind = [&] { ++calls; return true; };
	ASSERT_TRUE(binding.Update(geometry, bind));
	for (int frame = 0; frame < 60; frame++)
		ASSERT_TRUE(binding.Update(geometry, bind));
	EXPECT_EQ(calls, 1);
	for (int* field : {&geometry.x, &geometry.y, &geometry.width, &geometry.height, &geometry.display})
	{
		++*field;
		ASSERT_TRUE(binding.Update(geometry, bind));
		ASSERT_TRUE(binding.Update(geometry, bind));
	}
	EXPECT_EQ(calls, 6);
	// A new session must receive a bind even when the window has not moved.
	binding.Reset();
	EXPECT_TRUE(binding.Update(geometry, bind));
	EXPECT_EQ(calls, 7);
}

TEST(DisplayXR, FailedWindowBindRetriesWithoutCachingTheFailedGeometry)
{
	DisplayXRPolicy::WindowBinding binding;
	const DisplayXRPolicy::WindowGeometry original{0, 0, 2560, 1600, 0};
	auto moved = original;
	moved.x = 20;
	EXPECT_FALSE(binding.Update(original, [] { return false; }));
	EXPECT_TRUE(binding.Update(original, [] { return true; }));
	EXPECT_FALSE(binding.Update(moved, [] { return false; }));
	int calls = 0;
	const auto bind = [&] { ++calls; return true; };
	EXPECT_TRUE(binding.Update(original, bind));
	EXPECT_EQ(calls, 0);
	EXPECT_TRUE(binding.Update(moved, bind));
	EXPECT_EQ(calls, 1);
}

TEST(DisplayXR, DetectionPreservesOrdinaryChoicesAndRetainsUnavailableSelection)
{
	EXPECT_EQ(DisplayXRPolicy::ModeChoices(false, 1), (std::vector<int>{0, 1, 2, 3, 4}));
	EXPECT_EQ(DisplayXRPolicy::ModeChoices(true, 1), (std::vector<int>{5, 0, 1, 2, 3, 4}));
	EXPECT_EQ(DisplayXRPolicy::ModeChoices(false, 5), (std::vector<int>{5, 0, 1, 2, 3, 4}));
}

TEST(DisplayXR, PermissionsPauseAndResizeDoNotChangeStereoAllocation)
{
	const bool render = DisplayXRPolicy::RenderStereo(true, true);
	ASSERT_TRUE(render);
	EXPECT_FALSE(DisplayXRPolicy::Weave(render, true, true, false, true)); // permission dialog
	EXPECT_TRUE(DisplayXRPolicy::Weave(render, true, true, true, true));
	EXPECT_FALSE(DisplayXRPolicy::Weave(render, true, false, true, true)); // pause menu
	EXPECT_FALSE(DisplayXRPolicy::Weave(render, false, true, true, true)); // background
	EXPECT_FALSE(DisplayXRPolicy::Weave(render, true, true, true, false)); // resize in flight
	EXPECT_TRUE(DisplayXRPolicy::Weave(render, true, true, true, true)); // recovered
	EXPECT_FALSE(DisplayXRPolicy::RenderStereo(false, true)); // runtime removed
	EXPECT_FALSE(DisplayXRPolicy::RenderStereo(true, false)); // incompatible graphics
}

TEST(DisplayXR, NativePixelAlignmentUsesFullSurfaceAndAcceptsOddWidths)
{
	EXPECT_TRUE(DisplayXRPolicy::MatchesSurface(2560, 1600, 2560, 1600));
	EXPECT_TRUE(DisplayXRPolicy::MatchesSurface(2559, 1599, 2559, 1599));
	EXPECT_FALSE(DisplayXRPolicy::MatchesSurface(2560, 1600, 1280, 800)); // hardware scaler
	EXPECT_FALSE(DisplayXRPolicy::MatchesSurface(2560, 1600, 1600, 2560)); // pre-rotation
	EXPECT_FALSE(DisplayXRPolicy::MatchesSurface(2560, 1600, 2560, 1552)); // UI safe inset
	EXPECT_FALSE(DisplayXRPolicy::MatchesSurface(0, 0, 0, 0)); // destroyed surface
	EXPECT_FALSE(DisplayXRPolicy::MatchesSurface(1, 1, 1, 1));
}

TEST(DisplayXR, OutputMustMatchBothRuntimeMetadataAndActualImportedBuffer)
{
	EXPECT_TRUE(DisplayXRPolicy::OutputMatches(2560, 1600, 2560, 1600, 2560, 1600));
	EXPECT_TRUE(DisplayXRPolicy::OutputMatches(2559, 1599, 2559, 1599, 2559, 1599));
	EXPECT_FALSE(DisplayXRPolicy::OutputMatches(2560, 1600, 2560, 1600, 1280, 800));
	EXPECT_FALSE(DisplayXRPolicy::OutputMatches(2560, 1600, 1280, 800, 2560, 1600));
	EXPECT_FALSE(DisplayXRPolicy::OutputMatches(0, 0, 0, 0, 0, 0));
}

TEST(DisplayXR, StaleOrRemovedRuntimeProbeCannotReviveAvailability)
{
	EXPECT_TRUE(DisplayXRPolicy::CanApplyProbe(7, 7, true, true, true));
	EXPECT_FALSE(DisplayXRPolicy::CanApplyProbe(7, 8, true, true, true)); // Activity/permission changed
	EXPECT_FALSE(DisplayXRPolicy::CanApplyProbe(7, 7, false, true, true)); // backgrounded
	EXPECT_FALSE(DisplayXRPolicy::CanApplyProbe(7, 7, true, true, false)); // runtime removed on known panel
	EXPECT_FALSE(DisplayXRPolicy::CanApplyProbe(7, 7, true, false, true));
}

TEST(DisplayXR, OverlayIsReusedOnlyAfterAnAcceptedSubmitOfTheSameUi)
{
	DisplayXRPolicy::OverlayReuse reuse;
	EXPECT_FALSE(reuse.Unchanged(7)); // Nothing submitted yet.
	reuse.Submitted(true, true, 7);
	EXPECT_TRUE(reuse.Unchanged(7));
	EXPECT_FALSE(reuse.Unchanged(8)); // Different UI: copy it.
	reuse.Submitted(true, true, 8);
	EXPECT_TRUE(reuse.Unchanged(8));
	// A refused submit leaves the runtime without a known copy.
	reuse.Submitted(false, true, 8);
	EXPECT_FALSE(reuse.Unchanged(8));
	reuse.Submitted(true, true, 8);
	// A frame without UI chains no overlay; the next UI frame is copied again.
	reuse.Submitted(true, false, 8);
	EXPECT_FALSE(reuse.Unchanged(8));
	// A new buffer or session never holds the old pixels.
	reuse.Submitted(true, true, 8);
	reuse.Reset();
	EXPECT_FALSE(reuse.Unchanged(8));
}
