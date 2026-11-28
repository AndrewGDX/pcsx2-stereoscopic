// SPDX-License-Identifier: GPL-3.0+
package com.armsx2.ui.settings

import androidx.compose.runtime.*
import androidx.compose.foundation.layout.*
import androidx.compose.material3.*
import androidx.compose.ui.Modifier
import androidx.compose.ui.unit.dp
import com.armsx2.config.Settings
import com.armsx2.ui.InGameOverlay

@Composable
fun StereoscopySection(state: MutableState<Settings>) {
    val settings = state.value
    val stereo = settings.stereoscopy
    fun update(value: com.armsx2.config.StereoscopySettings) {
        InGameOverlay.saveSettings(state.value.copy(stereoscopy = value))
    }
    CollapsibleSection("Stereoscopic 3D", initiallyExpanded = true) {
        Text("3D rendering requires a hardware renderer. Software rendering stays in 2D.")
        val dxr = com.armsx2.runtime.DisplayXRState
        val ordinaryModes = listOf("Off", "Half SBS (Side-by-Side)", "Full SBS (Side-by-Side)", "Half TAB (Top-and-Bottom)", "Full TAB (Top-and-Bottom)")
        val modes = if (dxr.runtimeAvailable || stereo.stereoMode == "DisplayXR") listOf("DisplayXR") + ordinaryModes else ordinaryModes
        SegmentedRow("Stereoscopic 3D Mode", modes.map { if (it == "DisplayXR" && !dxr.runtimeAvailable) "DisplayXR (unavailable)" else it },
            modes.indexOf(stereo.stereoMode).coerceAtLeast(0), field = "stereoMode") {
            update(stereo.copy(stereoMode = modes[it]))
            if (modes[it] == "DisplayXR") com.armsx2.runtime.DisplayXRSupport.retryCurrent()
        }
        if (dxr.status != 0 || stereo.stereoMode == "DisplayXR") {
            Text(dxr.reason.ifBlank { "DisplayXR requires a compatible Android Vulkan device and a separately installed runtime." })
            Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                TextButton(onClick = { com.armsx2.runtime.DisplayXRSupport.openCurrentGuide() }) { Text("DisplayXR installation and setup") }
                if (stereo.stereoMode == "DisplayXR") {
                    TextButton(onClick = { com.armsx2.runtime.DisplayXRSupport.retryCurrent() }) { Text("Retry DisplayXR") }
                }
            }
        }
        if (stereo.stereoMode != "Off") {
            SegmentedRow("Dominant Eye", listOf("No (default)", "Left", "Right"), listOf("No (default)", "Left", "Right").indexOf(stereo.stereoDominantEye).coerceAtLeast(0), field = "stereoDominantEye") { update(stereo.copy(stereoDominantEye = listOf("No (default)", "Left", "Right")[it])) }
        }
        if (stereo.stereoMode != "Off") {
            ToggleRow("Swap Eyes", stereo.stereoSwapEyes, field = "stereoSwapEyes") { update(stereo.copy(stereoSwapEyes = it)) }
        }
        if (stereo.stereoMode != "Off") {
            IntSliderRow("Separation", (stereo.stereoSeparation * 10).toInt(), 0, 1000, field = "stereoSeparation", valueFormatter = { "%.1f".format(it / 10.0f) }) { update(stereo.copy(stereoSeparation = it / 10.0f)) }
        }
        if (stereo.stereoMode != "Off") {
            IntSliderRow("Convergence", (stereo.stereoConvergence * 10).toInt(), 0, 10000, field = "stereoConvergence", valueFormatter = { "%.1f".format(it / 10.0f) }) { update(stereo.copy(stereoConvergence = it / 10.0f)) }
        }
        if (stereo.stereoMode != "Off") {
            SegmentedRow("UI Detection Mode", listOf("Off", "Safe", "Advanced", "Unsafe"), stereo.stereoUiDetectMode, field = "stereoUiDetectMode") { update(stereo.copy(stereoUiDetectMode = it)) }
        }
        if (stereo.stereoMode != "Off") {
            IntSliderRow("UI Depth", (stereo.stereoUiDepth * 10).toInt(), -1000, 500, field = "stereoUiDepth", valueFormatter = { "%.1f".format(it / 10.0f) }) { update(stereo.copy(stereoUiDepth = it / 10.0f)) }
        }
        if (stereo.stereoMode != "Off") {
            IntSliderRow("Second Layer Parallax", (stereo.stereoUiSecondLayerDepth * 10).toInt(), -250, 250, field = "stereoUiSecondLayerDepth", valueFormatter = { "%.1f".format(it / 10.0f) }) { update(stereo.copy(stereoUiSecondLayerDepth = it / 10.0f)) }
        }
        if (stereo.stereoMode != "Off" && stereo.stereoUiDetectMode != 0) {
            IntSliderRow("UI Detection Threshold", stereo.stereoUiDetectThreshold, 0, 1000, field = "stereoUiDetectThreshold") { update(stereo.copy(stereoUiDetectThreshold = it)) }
        }
        if (stereo.stereoMode != "Off") {
            ToggleRow("UI Detect 1: Reject Z Test Always", stereo.stereoRejectZTestAlways, field = "stereoRejectZTestAlways") { update(stereo.copy(stereoRejectZTestAlways = it)) }
        }
        if (stereo.stereoMode != "Off") {
            ToggleRow("UI Detect 2: Require ZTST GEQUAL/GREATER", stereo.stereoStencilRequireZTestGequal, field = "stereoStencilRequireZTestGequal") { update(stereo.copy(stereoStencilRequireZTestGequal = it)) }
        }
        if (stereo.stereoMode != "Off") {
            ToggleRow("UI Detect 3: Require Varying Z", stereo.stereoRequireZVaries, field = "stereoRequireZVaries") { update(stereo.copy(stereoRequireZVaries = it)) }
        }
        if (stereo.stereoMode != "Off") {
            ToggleRow("UI Detect 4: Reject Fixed Q", stereo.stereoRejectFixedQ, field = "stereoRejectFixedQ") { update(stereo.copy(stereoRejectFixedQ = it)) }
        }
        if (stereo.stereoMode != "Off") {
            ToggleRow("UI Detect 5: Sky Depth", stereo.stereoUiDetectSkyDepth, field = "stereoUiDetectSkyDepth") { update(stereo.copy(stereoUiDetectSkyDepth = it)) }
        }
        if (stereo.stereoMode != "Off") {
            ToggleRow("UI Detect 6: Fixed ST (FST)", stereo.stereoUiDetectFst, field = "stereoUiDetectFst") { update(stereo.copy(stereoUiDetectFst = it)) }
        }
        if (stereo.stereoMode != "Off") {
            ToggleRow("UI Detect: Fullscreen Draw Area", stereo.stereoUiDetectFullscreenDrawArea, field = "stereoUiDetectFullscreenDrawArea") { update(stereo.copy(stereoUiDetectFullscreenDrawArea = it)) }
        }
        if (stereo.stereoMode != "Off") {
            ToggleRow("UI Detect: Fullscreen Sprite", stereo.stereoUiDetectFullscreenSprite, field = "stereoUiDetectFullscreenSprite") { update(stereo.copy(stereoUiDetectFullscreenSprite = it)) }
        }
        if (stereo.stereoMode != "Off") {
            ToggleRow("UI Second Layer 1: Fullscreen Draw Area", stereo.stereoUiSecondLayerSelector1, field = "stereoUiSecondLayerSelector1") { update(stereo.copy(stereoUiSecondLayerSelector1 = it)) }
        }
        if (stereo.stereoMode != "Off") {
            ToggleRow("UI Second Layer 2: Require Z Varies  Reject Fixed Q", stereo.stereoUiSecondLayerSelector2, field = "stereoUiSecondLayerSelector2") { update(stereo.copy(stereoUiSecondLayerSelector2 = it)) }
        }
        if (stereo.stereoMode != "Off") {
            ToggleRow("UI Second Layer 3: No Blend Mix", stereo.stereoUiSecondLayerSelector3, field = "stereoUiSecondLayerSelector3") { update(stereo.copy(stereoUiSecondLayerSelector3 = it)) }
        }
        if (stereo.stereoMode != "Off") {
            ToggleRow("UI Second Layer 4: No Color Blend Mix", stereo.stereoUiSecondLayerSelector4, field = "stereoUiSecondLayerSelector4") { update(stereo.copy(stereoUiSecondLayerSelector4 = it)) }
        }
        if (stereo.stereoMode != "Off") {
            ToggleRow("UI Second Layer 5: Advanced Selector", stereo.stereoUiSecondLayerSelector5, field = "stereoUiSecondLayerSelector5") { update(stereo.copy(stereoUiSecondLayerSelector5 = it)) }
        }
        if (stereo.stereoMode != "Off") {
            ToggleRow("Enable improved packed renderer", stereo.stereoPackedEnable, field = "stereoPackedEnable") { update(stereo.copy(stereoPackedEnable = it, stereoFeedbackLoopFix = if (it) 0 else stereo.stereoFeedbackLoopFix, stereoSbsRemapFix = if (it) 3 else stereo.stereoSbsRemapFix)) }
        }
        if (stereo.stereoMode != "Off" && stereo.stereoPackedEnable) {
            ToggleRow("Accurate integer framebuffer reads", stereo.stereoPackedIntegerReads, field = "stereoPackedIntegerReads") { update(stereo.copy(stereoPackedIntegerReads = it)) }
        }
        if (stereo.stereoMode != "Off" && stereo.stereoPackedEnable) {
            ToggleRow("Keep overlays at screen depth", stereo.stereoPackedMonoFullscreen, field = "stereoPackedMonoFullscreen") { update(stereo.copy(stereoPackedMonoFullscreen = it)) }
        }
        if (stereo.stereoMode != "Off" && stereo.stereoPackedEnable) {
            ToggleRow("Fix framebuffer effect depth", stereo.stereoPackedEffectDepthFix, field = "stereoPackedEffectDepthFix") { update(stereo.copy(stereoPackedEffectDepthFix = it)) }
        }
        if (stereo.stereoMode != "Off") {
            ToggleRow("Disable full framebuffer for each eye (Alternative Rendering)", stereo.stereoDisableCorrectSbsFramebufferSize, field = "stereoDisableCorrectSbsFramebufferSize") { update(stereo.copy(stereoDisableCorrectSbsFramebufferSize = it)) }
        }
        if (stereo.stereoMode != "Off") {
            ToggleRow("Picture-in-Picture Fix: Mono SBS Remap", stereo.stereoSbsRemapMono, field = "stereoSbsRemapMono") { update(stereo.copy(stereoSbsRemapMono = it)) }
        }
        if (stereo.stereoMode != "Off") {
            ToggleRow("Projection-aware stereo depth", stereo.stereoProjectionDepth, field = "stereoProjectionDepth") { update(stereo.copy(stereoProjectionDepth = it)) }
        }
        if (stereo.stereoMode != "Off") {
            SegmentedRow("Feedback Loop Fix", listOf("Off", "Safe", "Moderate", "Full"), stereo.stereoFeedbackLoopFix, field = "stereoFeedbackLoopFix") { update(stereo.copy(stereoFeedbackLoopFix = it)) }
        }
        if (stereo.stereoMode != "Off") {
            SegmentedRow("SBS Remap Fix", listOf("Off", "Safe", "Moderate", "Full"), stereo.stereoSbsRemapFix, field = "stereoSbsRemapFix") { update(stereo.copy(stereoSbsRemapFix = it)) }
        }
        if (stereo.stereoMode != "Off") {
            ToggleRow("Depth Fix: God of War, Gun", stereo.stereoCloseDepthFix, field = "stereoCloseDepthFix") { update(stereo.copy(stereoCloseDepthFix = it)) }
        }
        if (stereo.stereoMode != "Off") {
            ToggleRow("Sky Fix: Killzone, Gran Turismo 4", stereo.stereoSkyFix, field = "stereoSkyFix") { update(stereo.copy(stereoSkyFix = it)) }
        }
        if (stereo.stereoMode != "Off") {
            ToggleRow("Shadows Fix 0: Target Alpha Correction (CoD, Medal of Honor)", stereo.stereoRequireRtaCorrection, field = "stereoRequireRtaCorrection") { update(stereo.copy(stereoRequireRtaCorrection = it)) }
        }
        if (stereo.stereoMode != "Off") {
            ToggleRow("Shadows Fix 1: Fix Stencil Shadows (Tekken 5, MGS 3, MK)", stereo.stereoFixStencilShadows1, field = "stereoFixStencilShadows1") { update(stereo.copy(stereoFixStencilShadows1 = it)) }
        }
        if (stereo.stereoMode != "Off") {
            ToggleRow("Shadows Fix 2: Alternate Stencil Shadows (Flatout)", stereo.stereoFixStencilShadows2, field = "stereoFixStencilShadows2") { update(stereo.copy(stereoFixStencilShadows2 = it)) }
        }
        if (stereo.stereoMode != "Off") {
            ToggleRow("Shadows Fix 3: Fix Stencil Shadows (God of War)", stereo.stereoFixStencilShadows3, field = "stereoFixStencilShadows3") { update(stereo.copy(stereoFixStencilShadows3 = it)) }
        }
        if (stereo.stereoMode != "Off") {
            ToggleRow("Shadows Fix 4: Correct Inverted Depth Shadows", stereo.stereoFixStencilShadows4, field = "stereoFixStencilShadows4") { update(stereo.copy(stereoFixStencilShadows4 = it)) }
        }
        if (stereo.stereoMode != "Off") {
            ToggleRow("PostFX Overlay Fix 1: Reject Region Rect", stereo.stereoRejectRegionRect, field = "stereoRejectRegionRect") { update(stereo.copy(stereoRejectRegionRect = it)) }
        }
        if (stereo.stereoMode != "Off") {
            ToggleRow("PostFX Overlay Fix 2: Reject TFX Decal", stereo.stereoRejectTfxDecal, field = "stereoRejectTfxDecal") { update(stereo.copy(stereoRejectTfxDecal = it)) }
        }
        if (stereo.stereoMode != "Off") {
            var draft by remember(stereo.stereoConvergenceCycleValues) { mutableStateOf(stereo.stereoConvergenceCycleValues) }
            OutlinedTextField(draft, { draft = it }, label = { Text("Convergence cycle values") }, modifier = Modifier.fillMaxWidth())
            TextButton(onClick = { update(stereo.copy(stereoConvergenceCycleValues = draft)) }) { Text("Save convergence sequence") }
        }
        Text("Live overlay: L1 + L2 + L3. D-pad adjusts; Cross confirms; Triangle resets; Circle closes.")
        Text("Use the session menu to open the stereo overlay or cycle convergence.")
    }
}
