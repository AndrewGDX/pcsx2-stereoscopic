// SPDX-License-Identifier: GPL-3.0+
#pragma once

#include <string>

#if defined(__ANDROID__) && !defined(ENABLE_LIBRETRO)
void MetaStereo_SetRendering(bool selected, bool hardware);
bool MetaStereo_Ready();
bool MetaStereo_CanPresent();
bool MetaStereo_Detected();
std::string MetaStereo_GetReason();
#else
inline void MetaStereo_SetRendering(bool, bool) {}
inline bool MetaStereo_Ready() { return false; }
inline bool MetaStereo_CanPresent() { return true; }
inline bool MetaStereo_Detected() { return false; }
inline std::string MetaStereo_GetReason() { return "Meta stereo requires Horizon OS API 207 or later."; }
#endif
