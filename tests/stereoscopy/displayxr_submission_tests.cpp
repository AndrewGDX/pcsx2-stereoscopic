// SPDX-License-Identifier: GPL-3.0+
#include "GS/DisplayXRSubmission.h"
#include <gtest/gtest.h>

TEST(DisplayXRSubmission, FakeRuntimeReceivesWindowSizedSbsAndSeparateMonoOverlay)
{
	int atlas, overlay;
	for (const auto& size : {std::pair{2560, 1600}, std::pair{2559, 1599}})
	{
		DisplayXRSubmission frame(size.first, size.second, 17, 31, 2, &atlas, &overlay, 42);
		// Follow the same pNext chain a runtime consumes, rather than inspecting
		// only the builder's fields. Missing rects silently changes the SBS contract.
		const auto* rects = static_cast<const XrWeaveSubmitRectsDXR*>(frame.info.next);
		ASSERT_EQ(rects->type, XR_TYPE_WEAVE_SUBMIT_RECTS_DXR);
		ASSERT_EQ(rects->rectCount, 1u);
		EXPECT_EQ(rects->rects->offset.x, 0);
		EXPECT_EQ(rects->rects->extent.width, size.first);
		EXPECT_EQ(rects->rects->extent.height, size.second);
		EXPECT_EQ(frame.info.inputTexture, &atlas);
		EXPECT_EQ(frame.info.firstChunk, XR_TRUE);
		const auto* sync = static_cast<const XrWeaveSubmitSyncDXR*>(rects->next);
		ASSERT_EQ(sync->type, XR_TYPE_WEAVE_SUBMIT_SYNC_DXR);
		EXPECT_EQ(sync->acquireFenceFd, 42);
		const auto* ui = static_cast<const XrWeaveSubmitOverlaysDXR*>(sync->next);
		ASSERT_EQ(ui->type, XR_TYPE_WEAVE_SUBMIT_OVERLAYS_DXR);
		EXPECT_EQ(ui->overlayTexture, &overlay);
		const auto* handles = static_cast<const XrWeaveSubmitHandlesDXR*>(ui->next);
		ASSERT_EQ(handles->type, XR_TYPE_WEAVE_SUBMIT_HANDLES_DXR);
		EXPECT_EQ(handles->inputKind, XR_WEAVE_HANDLE_KIND_AHARDWAREBUFFER_DXR);
		EXPECT_EQ(handles->overlayKind, XR_WEAVE_HANDLE_KIND_AHARDWAREBUFFER_DXR);
		EXPECT_EQ(handles->next, nullptr);
		const auto* geometry = static_cast<const XrWeaveWindowGeometryDXR*>(frame.bind.next);
		ASSERT_EQ(geometry->type, XR_TYPE_WEAVE_WINDOW_GEOMETRY_DXR);
		EXPECT_EQ(geometry->windowOriginOnScreen.x, 17);
		EXPECT_EQ(geometry->windowOriginOnScreen.y, 31);
		EXPECT_EQ(geometry->displayId, 2);
		EXPECT_EQ(geometry->clientSize.width, size.first);
	}
}

TEST(DisplayXRSubmission, NoOverlayStillIncludesHandleKindsAndAcquireFence)
{
	int atlas;
	DisplayXRSubmission frame(2560, 1600, 0, 0, 0, &atlas, nullptr, -1);
	const auto* rects = static_cast<const XrWeaveSubmitRectsDXR*>(frame.info.next);
	const auto* sync = static_cast<const XrWeaveSubmitSyncDXR*>(rects->next);
	EXPECT_EQ(sync->acquireFenceFd, -1);
	const auto* handles = static_cast<const XrWeaveSubmitHandlesDXR*>(sync->next);
	EXPECT_EQ(handles->type, XR_TYPE_WEAVE_SUBMIT_HANDLES_DXR);
	EXPECT_EQ(handles->inputKind, XR_WEAVE_HANDLE_KIND_AHARDWAREBUFFER_DXR);
}

TEST(DisplayXRSubmission, UnchangedOverlayIsDeclaredOnlyWithAnOverlay)
{
	int atlas, overlay;
	DisplayXRSubmission reused(2560, 1600, 0, 0, 0, &atlas, &overlay, 42, true);
	const auto* rects = static_cast<const XrWeaveSubmitRectsDXR*>(reused.info.next);
	const auto* sync = static_cast<const XrWeaveSubmitSyncDXR*>(rects->next);
	const auto* ui = static_cast<const XrWeaveSubmitOverlaysDXR*>(sync->next);
	ASSERT_EQ(ui->type, XR_TYPE_WEAVE_SUBMIT_OVERLAYS_DXR);
	const auto* handles = static_cast<const XrWeaveSubmitHandlesDXR*>(ui->next);
	const auto* unchanged = static_cast<const XrWeaveSubmitOverlayUnchangedDXR*>(handles->next);
	ASSERT_NE(unchanged, nullptr);
	EXPECT_EQ(unchanged->type, XR_TYPE_WEAVE_SUBMIT_OVERLAY_UNCHANGED_DXR);
	EXPECT_EQ(unchanged->overlayUnchanged, XR_TRUE);
	EXPECT_EQ(unchanged->next, nullptr);

	// Without an overlay there is nothing to declare unchanged.
	DisplayXRSubmission none(2560, 1600, 0, 0, 0, &atlas, nullptr, 42, true);
	const auto* none_sync = static_cast<const XrWeaveSubmitSyncDXR*>(static_cast<const XrWeaveSubmitRectsDXR*>(none.info.next)->next);
	const auto* none_handles = static_cast<const XrWeaveSubmitHandlesDXR*>(none_sync->next);
	ASSERT_EQ(none_handles->type, XR_TYPE_WEAVE_SUBMIT_HANDLES_DXR);
	EXPECT_EQ(none_handles->next, nullptr);
}
