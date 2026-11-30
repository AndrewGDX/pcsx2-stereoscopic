// SPDX-License-Identifier: GPL-3.0+
#include "GS/MetaStereoPolicy.h"
#include "GS/StereoOutputPolicy.h"
#include <gtest/gtest.h>

TEST(MetaStereo, PresentationWaitsForDrainAndMatchingComposition)
{
	MetaStereoPolicy::Composition state;
	EXPECT_TRUE(state.CanPresent());
	state.desired = true;
	EXPECT_FALSE(state.CanPresent());
	const auto request = state.Begin();
	EXPECT_FALSE(state.Commit(request, true));
	EXPECT_TRUE(state.Quiesce(request));
	EXPECT_FALSE(state.Commit(request, false));
	EXPECT_TRUE(state.Commit(request, true));
	EXPECT_TRUE(state.Ready());
	EXPECT_TRUE(state.CanPresent());
}

TEST(MetaStereo, RapidModeChangesRejectStaleCallbacks)
{
	MetaStereoPolicy::Composition state;
	state.desired = true;
	const auto old_request = state.Begin();
	state.desired = false;
	const auto current = state.Begin();
	EXPECT_TRUE(state.Quiesce(current));
	EXPECT_FALSE(state.Quiesce(old_request));
	EXPECT_TRUE(state.quiesced);
	EXPECT_FALSE(state.Commit(old_request, true));
	EXPECT_TRUE(state.Commit(current, false));
	EXPECT_TRUE(state.CanPresent());
	EXPECT_FALSE(state.Ready());
}

TEST(MetaStereo, SurfaceRecreationInvalidatesEvenQuiescedWork)
{
	MetaStereoPolicy::Composition state;
	state.desired = true;
	const auto old_request = state.Begin();
	ASSERT_TRUE(state.Quiesce(old_request));
	state.DestroySurface();
	EXPECT_FALSE(state.Commit(old_request, true));
	EXPECT_FALSE(state.Ready());
	const auto recreated = state.Begin();
	ASSERT_TRUE(state.Quiesce(recreated));
	EXPECT_TRUE(state.Commit(recreated, true));
	EXPECT_TRUE(state.Ready());
}

TEST(MetaStereo, RendererOrCapabilityLossRequiresMonoAcknowledgement)
{
	MetaStereoPolicy::Composition state;
	state.desired = true;
	auto request = state.Begin();
	ASSERT_TRUE(state.Quiesce(request));
	ASSERT_TRUE(state.Commit(request, true));
	state.desired = false;
	EXPECT_FALSE(state.Ready());
	EXPECT_FALSE(state.CanPresent());
	request = state.Begin();
	ASSERT_TRUE(state.Quiesce(request));
	EXPECT_TRUE(state.Commit(request, false));
	EXPECT_TRUE(state.CanPresent());
}

TEST(MetaStereo, ResizeSuspendsPresentationEvenWhenCompositionIsUnchanged)
{
	MetaStereoPolicy::Composition state;
	state.desired = state.composed = true;
	const auto request = state.Begin();
	EXPECT_FALSE(state.CanPresent());
	ASSERT_TRUE(state.Quiesce(request));
	ASSERT_TRUE(state.Commit(request, true));
	EXPECT_TRUE(state.Ready());
}

TEST(MetaStereo, WindowedAppsWaitForASurfaceAndStandaloneRunnersRemainUsable)
{
	MetaStereoPolicy::Composition state;
	EXPECT_TRUE(state.CanPresent(false, false));
	EXPECT_FALSE(state.CanPresent(true, false));
	EXPECT_TRUE(state.CanPresent(true, true));
	state.desired = state.composed = true;
	EXPECT_FALSE(state.CanPresent(true, false));
	EXPECT_TRUE(state.CanPresent(true, true));
	state.Begin();
	EXPECT_FALSE(state.CanPresent(true, true));
}

TEST(StereoOutputs, DeviceModesAreFilteredAndSavedUnavailableModesRemainSelectable)
{
	using StereoOutputPolicy::ModeChoices;
	EXPECT_EQ(ModeChoices(false, false, 0), (std::vector<int>{0, 1, 2, 3, 4}));
	EXPECT_EQ(ModeChoices(false, true, 0), (std::vector<int>{6, 0, 1, 2, 3, 4}));
	EXPECT_EQ(ModeChoices(true, false, 0), (std::vector<int>{5, 0, 1, 2, 3, 4}));
	EXPECT_EQ(ModeChoices(true, true, 0), (std::vector<int>{6, 5, 0, 1, 2, 3, 4}));
	EXPECT_EQ(ModeChoices(false, false, 6), (std::vector<int>{6, 0, 1, 2, 3, 4}));
	EXPECT_EQ(ModeChoices(false, false, 5), (std::vector<int>{5, 0, 1, 2, 3, 4}));
}
