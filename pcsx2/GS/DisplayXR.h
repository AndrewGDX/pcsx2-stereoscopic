// SPDX-FileCopyrightText: 2026 PCSX2 Dev Team
// SPDX-License-Identifier: GPL-3.0+
#pragma once

#include <cstdint>
#include <string>

class GSDeviceVK;
class GSTextureVK;

enum class DisplayXRStatus
{
	Unsupported,
	Missing,
	Checking,
	Available,
	NeedsSetup,
	Failed
};

#if defined(__ANDROID__) && defined(ENABLE_VULKAN) && !defined(ENABLE_LIBRETRO)
DisplayXRStatus DisplayXR_GetStatus();
std::string DisplayXR_GetReason();
bool DisplayXR_Eligible();
bool DisplayXR_RuntimeAvailable();
bool DisplayXR_Available();
bool DisplayXR_Selected();
bool DisplayXR_Active();
void DisplayXR_SetSelected(bool selected);
void DisplayXR_SetHardwareRendering(bool hardware);
void DisplayXR_SetRenderSupport(const char* problem);
void DisplayXR_RequestRetry();
void DisplayXR_Update();
void DisplayXR_Stop(GSDeviceVK* device);
void DisplayXR_Destroy(GSDeviceVK* device);
// Begin returns an offscreen atlas, or nullptr for ordinary mono presentation.
GSTextureVK* DisplayXR_Begin(GSDeviceVK* device, unsigned frame, int width, int height);
// Optional diagnostic pattern, recorded inside the active atlas render pass.
void DisplayXR_DrawTestPattern(GSDeviceVK* device, GSTextureVK* atlas);
// After the UI pass: whether it drew anything, and a hash of what it drew.
void DisplayXR_SetOverlay(GSDeviceVK* device, unsigned frame, bool drawn, uint64_t hash);
// After the main queue submission, before ordinary swapchain presentation.
bool DisplayXR_Present(GSDeviceVK* device, unsigned frame, GSTextureVK* backbuffer, void* semaphore);
// Present feedback (XR_DXR_weave v21): the VK_GOOGLE_display_timing presentID to tag the
// swapchain present of the frame just woven with, or 0 to present untagged.
uint32_t DisplayXR_PresentId(GSDeviceVK* device);
// After a tagged present: collect the platform's present times of earlier frames (a VkSwapchainKHR).
void DisplayXR_CollectPresentTimes(GSDeviceVK* device, void* swapchain);
#else
inline DisplayXRStatus DisplayXR_GetStatus() { return DisplayXRStatus::Unsupported; }
inline std::string DisplayXR_GetReason() { return {}; }
inline bool DisplayXR_Eligible() { return false; }
inline bool DisplayXR_RuntimeAvailable() { return false; }
inline bool DisplayXR_Available() { return false; }
inline bool DisplayXR_Selected() { return false; }
inline bool DisplayXR_Active() { return false; }
inline void DisplayXR_SetSelected(bool) {}
inline void DisplayXR_SetHardwareRendering(bool) {}
inline void DisplayXR_SetRenderSupport(const char*) {}
inline void DisplayXR_RequestRetry() {}
inline void DisplayXR_Update() {}
inline void DisplayXR_Stop(GSDeviceVK*) {}
inline void DisplayXR_Destroy(GSDeviceVK*) {}
inline GSTextureVK* DisplayXR_Begin(GSDeviceVK*, unsigned, int, int) { return nullptr; }
inline void DisplayXR_DrawTestPattern(GSDeviceVK*, GSTextureVK*) {}
inline void DisplayXR_SetOverlay(GSDeviceVK*, unsigned, bool, uint64_t) {}
inline bool DisplayXR_Present(GSDeviceVK*, unsigned, GSTextureVK*, void*) { return true; }
inline uint32_t DisplayXR_PresentId(GSDeviceVK*) { return 0; }
inline void DisplayXR_CollectPresentTimes(GSDeviceVK*, void*) {}
#endif
