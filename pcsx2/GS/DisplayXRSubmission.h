// SPDX-License-Identifier: GPL-3.0+
#pragma once

#include "displayxr/XR_DXR_weave.h"

// Owns the self-referential pNext chains until the synchronous OpenXR call
// returns. Testable without a runtime, JNI, Vulkan, or Android hardware buffers.
struct DisplayXRSubmission
{
	XrWeaveWindowGeometryDXR geometry{XR_TYPE_WEAVE_WINDOW_GEOMETRY_DXR};
	XrWeaveBindWindowInfoDXR bind{XR_TYPE_WEAVE_BIND_WINDOW_INFO_DXR};
	XrWeaveSubmitHandlesDXR handles{XR_TYPE_WEAVE_SUBMIT_HANDLES_DXR};
	XrWeaveSubmitOverlaysDXR overlays{XR_TYPE_WEAVE_SUBMIT_OVERLAYS_DXR};
	XrWeaveSubmitSyncDXR sync{XR_TYPE_WEAVE_SUBMIT_SYNC_DXR};
	XrRect2Di window{};
	XrWeaveSubmitRectsDXR rects{XR_TYPE_WEAVE_SUBMIT_RECTS_DXR};
	XrWeaveSubmitInfoDXR info{XR_TYPE_WEAVE_SUBMIT_INFO_DXR};
	XrWeaveSubmitOverlayUnchangedDXR unchanged{XR_TYPE_WEAVE_SUBMIT_OVERLAY_UNCHANGED_DXR};

	DisplayXRSubmission(int width, int height, int x, int y, int display, void* atlas, void* overlay, int acquire_fd,
		bool overlay_unchanged = false)
	{
		// Lets the runtime reuse its filtered copy of a static overlay.
		unchanged.overlayUnchanged = XR_TRUE;
		if (overlay && overlay_unchanged)
			handles.next = &unchanged;
		geometry.windowOriginOnScreen = {x, y};
		geometry.clientSize = {width, height};
		geometry.displayId = display;
		bind.next = &geometry;
		handles.inputKind = handles.overlayKind = XR_WEAVE_HANDLE_KIND_AHARDWAREBUFFER_DXR;
		overlays.next = &handles;
		overlays.overlayTexture = overlay;
		sync.next = overlay ? static_cast<const void*>(&overlays) : static_cast<const void*>(&handles);
		sync.acquireFenceFd = acquire_fd;
		// This chain explicitly selects a WINDOW-sized squeezed SBS atlas.
		// Omitting it selects the different two-full-width-views contract.
		window.extent = {width, height};
		rects.next = &sync;
		rects.rectCount = 1;
		rects.rects = &window;
		info.next = &rects;
		info.inputTexture = atlas;
		info.rect = window;
		info.firstChunk = XR_TRUE;
	}
	DisplayXRSubmission(const DisplayXRSubmission&) = delete;
	DisplayXRSubmission& operator=(const DisplayXRSubmission&) = delete;
};
