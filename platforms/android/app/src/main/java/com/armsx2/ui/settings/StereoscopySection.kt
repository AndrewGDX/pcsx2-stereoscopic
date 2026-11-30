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
        Text("Stereo Output", style = MaterialTheme.typography.titleMedium, modifier = Modifier.padding(top = 16.dp, bottom = 4.dp))
        val dxr = com.armsx2.runtime.DisplayXRState
        val meta = com.armsx2.runtime.MetaStereoState
        val modes = com.armsx2.runtime.MetaStereoPolicy.modeChoices(meta.detected, dxr.runtimeAvailable, stereo.stereoMode)
        SegmentedRow("Stereoscopic 3D Mode", modes.map { when {
            it == "DisplayXR" && !dxr.runtimeAvailable -> "DisplayXR (unavailable)"
            it == "meta" && !meta.supported -> "meta (unavailable)"
            else -> it
        } },
            modes.indexOf(stereo.stereoMode).coerceAtLeast(0), field = "stereoMode") {
            update(stereo.copy(stereoMode = modes[it]))
            com.armsx2.runtime.MetaStereoSupport.refreshCurrent()
            if (modes[it] == "DisplayXR") com.armsx2.runtime.DisplayXRSupport.retryCurrent()
        }
        if (stereo.stereoMode == "meta") Text(meta.reason)
        if (dxr.status != 0 || stereo.stereoMode == "DisplayXR") {
            Text(dxr.reason.ifBlank { "DisplayXR requires a compatible Android Vulkan device and a separately installed runtime." })
            Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                TextButton(onClick = { com.armsx2.runtime.DisplayXRSupport.openCurrentGuide() }) { Text("DisplayXR installation and setup") }
                if (stereo.stereoMode == "DisplayXR") {
                    TextButton(onClick = { com.armsx2.runtime.DisplayXRSupport.retryCurrent() }) { Text("Retry DisplayXR") }
                }
            }
        }
        CompositionLocalProvider(LocalSettingEnabled provides (stereo.stereoMode != "Off")) {
            SegmentedRow("Dominant Eye", listOf("No (default)", "Left", "Right"), listOf("No (default)", "Left", "Right").indexOf(stereo.stereoDominantEye).coerceAtLeast(0), field = "stereoDominantEye") { update(stereo.copy(stereoDominantEye = listOf("No (default)", "Left", "Right")[it])) }
        }
        CompositionLocalProvider(LocalSettingEnabled provides (stereo.stereoMode != "Off")) {
            ToggleRow("Swap Eyes", stereo.stereoSwapEyes, field = "stereoSwapEyes") { update(stereo.copy(stereoSwapEyes = it)) }
        }
        Text("Depth", style = MaterialTheme.typography.titleMedium, modifier = Modifier.padding(top = 16.dp, bottom = 4.dp))
        CompositionLocalProvider(LocalSettingEnabled provides (stereo.stereoMode != "Off")) {
            IntSliderRow("Separation", (stereo.stereoSeparation * 10).toInt(), 0, 1000, field = "stereoSeparation", valueFormatter = { "%.1f".format(it / 10.0f) }) { update(stereo.copy(stereoSeparation = it / 10.0f)) }
        }
        CompositionLocalProvider(LocalSettingEnabled provides (stereo.stereoMode != "Off")) {
            IntSliderRow("Convergence", (stereo.stereoConvergence * 10).toInt(), 0, 10000, field = "stereoConvergence", valueFormatter = { "%.1f".format(it / 10.0f) }) { update(stereo.copy(stereoConvergence = it / 10.0f)) }
        }
        CompositionLocalProvider(LocalSettingEnabled provides (stereo.stereoMode != "Off")) {
            var draft by remember(stereo.stereoConvergenceCycleValues) { mutableStateOf(stereo.stereoConvergenceCycleValues) }
            OutlinedTextField(draft, { draft = it }, label = { Text("Convergence cycle values") }, modifier = Modifier.fillMaxWidth())
            TextButton(enabled = stereo.stereoMode != "Off", onClick = { update(stereo.copy(stereoConvergenceCycleValues = draft)) }) { Text("Save convergence sequence") }
        }
        Text("Live overlay: L1 + L2 + L3. D-pad adjusts; Cross confirms; Triangle resets; Circle closes.")
        Text("UI Detection", style = MaterialTheme.typography.titleMedium, modifier = Modifier.padding(top = 16.dp, bottom = 4.dp))
        CompositionLocalProvider(LocalSettingEnabled provides (stereo.stereoMode != "Off")) {
            SegmentedRow("UI Detection Mode", listOf("Off", "Safe", "Advanced", "Unsafe"), stereo.stereoUiDetectMode, field = "stereoUiDetectMode") { update(stereo.copy(stereoUiDetectMode = it)) }
        }
        CompositionLocalProvider(LocalSettingEnabled provides (stereo.stereoMode != "Off")) {
            IntSliderRow("UI Depth", (stereo.stereoUiDepth * 10).toInt(), -1000, 500, field = "stereoUiDepth", valueFormatter = { "%.1f".format(it / 10.0f) }) { update(stereo.copy(stereoUiDepth = it / 10.0f)) }
        }
        CompositionLocalProvider(LocalSettingEnabled provides (stereo.stereoMode != "Off")) {
            IntSliderRow("Second Layer Parallax", (stereo.stereoUiSecondLayerDepth * 10).toInt(), -250, 250, field = "stereoUiSecondLayerDepth", valueFormatter = { "%.1f".format(it / 10.0f) }) { update(stereo.copy(stereoUiSecondLayerDepth = it / 10.0f)) }
        }
        CompositionLocalProvider(LocalSettingEnabled provides (stereo.stereoMode != "Off" && stereo.stereoUiDetectMode != 0)) {
            IntSliderRow("UI Detection Threshold", stereo.stereoUiDetectThreshold, 0, 1000, field = "stereoUiDetectThreshold") { update(stereo.copy(stereoUiDetectThreshold = it)) }
        }
        Text("Additional UI Detection", style = MaterialTheme.typography.titleMedium, modifier = Modifier.padding(top = 16.dp, bottom = 4.dp))
        CompositionLocalProvider(LocalSettingEnabled provides (stereo.stereoMode != "Off")) {
            ToggleRow("UI Detect 1: Reject Z Test Always", stereo.stereoRejectZTestAlways, field = "stereoRejectZTestAlways") { update(stereo.copy(stereoRejectZTestAlways = it)) }
        }
        CompositionLocalProvider(LocalSettingEnabled provides (stereo.stereoMode != "Off")) {
            ToggleRow("UI Detect 2: Require ZTST GEQUAL/GREATER", stereo.stereoStencilRequireZTestGequal, field = "stereoStencilRequireZTestGequal") { update(stereo.copy(stereoStencilRequireZTestGequal = it)) }
        }
        CompositionLocalProvider(LocalSettingEnabled provides (stereo.stereoMode != "Off")) {
            ToggleRow("UI Detect 3: Require Varying Z", stereo.stereoRequireZVaries, field = "stereoRequireZVaries") { update(stereo.copy(stereoRequireZVaries = it)) }
        }
        CompositionLocalProvider(LocalSettingEnabled provides (stereo.stereoMode != "Off")) {
            ToggleRow("UI Detect 4: Reject Fixed Q", stereo.stereoRejectFixedQ, field = "stereoRejectFixedQ") { update(stereo.copy(stereoRejectFixedQ = it)) }
        }
        CompositionLocalProvider(LocalSettingEnabled provides (stereo.stereoMode != "Off")) {
            ToggleRow("UI Detect 5: Sky Depth", stereo.stereoUiDetectSkyDepth, field = "stereoUiDetectSkyDepth") { update(stereo.copy(stereoUiDetectSkyDepth = it)) }
        }
        CompositionLocalProvider(LocalSettingEnabled provides (stereo.stereoMode != "Off")) {
            ToggleRow("UI Detect 6: Fixed ST (FST)", stereo.stereoUiDetectFst, field = "stereoUiDetectFst") { update(stereo.copy(stereoUiDetectFst = it)) }
        }
        CompositionLocalProvider(LocalSettingEnabled provides (stereo.stereoMode != "Off")) {
            ToggleRow("UI Detect: Fullscreen Draw Area", stereo.stereoUiDetectFullscreenDrawArea, field = "stereoUiDetectFullscreenDrawArea") { update(stereo.copy(stereoUiDetectFullscreenDrawArea = it)) }
        }
        CompositionLocalProvider(LocalSettingEnabled provides (stereo.stereoMode != "Off")) {
            ToggleRow("UI Detect: Fullscreen Sprite", stereo.stereoUiDetectFullscreenSprite, field = "stereoUiDetectFullscreenSprite") { update(stereo.copy(stereoUiDetectFullscreenSprite = it)) }
        }
        Text("UI Second Layer Detection", style = MaterialTheme.typography.titleMedium, modifier = Modifier.padding(top = 16.dp, bottom = 4.dp))
        CompositionLocalProvider(LocalSettingEnabled provides (stereo.stereoMode != "Off")) {
            ToggleRow("UI Second Layer 1: Fullscreen Draw Area", stereo.stereoUiSecondLayerSelector1, field = "stereoUiSecondLayerSelector1") { update(stereo.copy(stereoUiSecondLayerSelector1 = it)) }
        }
        CompositionLocalProvider(LocalSettingEnabled provides (stereo.stereoMode != "Off")) {
            ToggleRow("UI Second Layer 2: Require Z Varies  Reject Fixed Q", stereo.stereoUiSecondLayerSelector2, field = "stereoUiSecondLayerSelector2") { update(stereo.copy(stereoUiSecondLayerSelector2 = it)) }
        }
        CompositionLocalProvider(LocalSettingEnabled provides (stereo.stereoMode != "Off")) {
            ToggleRow("UI Second Layer 3: No Blend Mix", stereo.stereoUiSecondLayerSelector3, field = "stereoUiSecondLayerSelector3") { update(stereo.copy(stereoUiSecondLayerSelector3 = it)) }
        }
        CompositionLocalProvider(LocalSettingEnabled provides (stereo.stereoMode != "Off")) {
            ToggleRow("UI Second Layer 4: No Color Blend Mix", stereo.stereoUiSecondLayerSelector4, field = "stereoUiSecondLayerSelector4") { update(stereo.copy(stereoUiSecondLayerSelector4 = it)) }
        }
        CompositionLocalProvider(LocalSettingEnabled provides (stereo.stereoMode != "Off")) {
            ToggleRow("UI Second Layer 5: Advanced Selector", stereo.stereoUiSecondLayerSelector5, field = "stereoUiSecondLayerSelector5") { update(stereo.copy(stereoUiSecondLayerSelector5 = it)) }
        }
        Text("Improved Packed Renderer", style = MaterialTheme.typography.titleMedium, modifier = Modifier.padding(top = 16.dp, bottom = 4.dp))
        CompositionLocalProvider(LocalSettingEnabled provides (stereo.stereoMode != "Off")) {
            ToggleRow("Enable improved packed renderer (recommended)", stereo.stereoPackedEnable, description = "Keep both eyes in one texture, automatically preserving each eye through sampling, uploads, copies, resizing, and readback. Uncheck to use the original stereo path.", field = "stereoPackedEnable") { update(stereo.copy(stereoPackedEnable = it, stereoFeedbackLoopFix = if (it) 0 else stereo.stereoFeedbackLoopFix, stereoSbsRemapFix = if (it) 3 else stereo.stereoSbsRemapFix)) }
        }
        CompositionLocalProvider(LocalSettingEnabled provides (stereo.stereoMode != "Off" && stereo.stereoPackedEnable)) {
            ToggleRow("Remap integer / depth / region reads (recommended)", stereo.stereoPackedIntegerReads, description = "Resolve raw texture, depth, and region reads into the matching eye. Breaks shadows in King Kong. Requires the improved packed renderer.", field = "stereoPackedIntegerReads") { update(stereo.copy(stereoPackedIntegerReads = it)) }
        }
        CompositionLocalProvider(LocalSettingEnabled provides (stereo.stereoMode != "Off" && stereo.stereoPackedEnable)) {
            ToggleRow("Keep overlays at screen depth (recommended)", stereo.stereoPackedMonoFullscreen, description = "Suppress geometry disparity for full-coverage screen sprites, including layers that retain depth testing. Sometimes breaks the depth of flat sprites. Requires the improved packed renderer.", field = "stereoPackedMonoFullscreen") { update(stereo.copy(stereoPackedMonoFullscreen = it)) }
        }
        CompositionLocalProvider(LocalSettingEnabled provides (stereo.stereoMode != "Off" && stereo.stereoPackedEnable)) {
            ToggleRow("Fix framebuffer effect depth", stereo.stereoPackedEffectDepthFix, description = "Keep framebuffer-image effects at screen depth while preserving world depth for fixed-UV and varying-Q meshes. Breaks several polygons in Need for Speed: Most Wanted, car lights in Need for Speed: Carbon, and the sword trail in Devil May Cry 3. Fixes smoke glow in GTA, places reflections at the correct depth in Onimusha and God of War, and fixes water in Shadow of the Colossus. Enable per game as needed. Requires the improved packed renderer.", field = "stereoPackedEffectDepthFix") { update(stereo.copy(stereoPackedEffectDepthFix = it)) }
        }
        Text("Presentation Fixes", style = MaterialTheme.typography.titleMedium, modifier = Modifier.padding(top = 16.dp, bottom = 4.dp))
        CompositionLocalProvider(LocalSettingEnabled provides (stereo.stereoMode != "Off")) {
            ToggleRow("Disable full framebuffer for each eye (Alternative Rendering)", stereo.stereoDisableCorrectSbsFramebufferSize, field = "stereoDisableCorrectSbsFramebufferSize") { update(stereo.copy(stereoDisableCorrectSbsFramebufferSize = it)) }
        }
        CompositionLocalProvider(LocalSettingEnabled provides (stereo.stereoMode != "Off")) {
            ToggleRow("Picture-in-Picture Fix: Mono SBS Remap", stereo.stereoSbsRemapMono, field = "stereoSbsRemapMono") { update(stereo.copy(stereoSbsRemapMono = it)) }
        }
        CompositionLocalProvider(LocalSettingEnabled provides (stereo.stereoMode != "Off")) {
            ToggleRow("Projection-aware stereo depth", stereo.stereoProjectionDepth, field = "stereoProjectionDepth") { update(stereo.copy(stereoProjectionDepth = it)) }
        }
        CompositionLocalProvider(LocalSettingEnabled provides (stereo.stereoMode != "Off")) {
            SegmentedRow("Feedback Loop Fix", listOf("Off", "Safe", "Moderate", "Full"), stereo.stereoFeedbackLoopFix, field = "stereoFeedbackLoopFix") { update(stereo.copy(stereoFeedbackLoopFix = it)) }
        }
        CompositionLocalProvider(LocalSettingEnabled provides (stereo.stereoMode != "Off")) {
            SegmentedRow("SBS Remap Fix", listOf("Off", "Safe", "Moderate", "Full"), stereo.stereoSbsRemapFix, field = "stereoSbsRemapFix") { update(stereo.copy(stereoSbsRemapFix = it)) }
        }
        Text("Rendering Fixes", style = MaterialTheme.typography.titleMedium, modifier = Modifier.padding(top = 16.dp, bottom = 4.dp))
        CompositionLocalProvider(LocalSettingEnabled provides (stereo.stereoMode != "Off")) {
            ToggleRow("Depth Fix: God of War, Gun", stereo.stereoCloseDepthFix, description = "Depth Fix: God of War, Gun", field = "stereoCloseDepthFix") { update(stereo.copy(stereoCloseDepthFix = it)) }
        }
        CompositionLocalProvider(LocalSettingEnabled provides (stereo.stereoMode != "Off")) {
            ToggleRow("Sky Fix: Killzone, Gran Turismo 4", stereo.stereoSkyFix, description = "Sky Fix: Killzone, Gran Turismo 4", field = "stereoSkyFix") { update(stereo.copy(stereoSkyFix = it)) }
        }
        CompositionLocalProvider(LocalSettingEnabled provides (stereo.stereoMode != "Off")) {
            ToggleRow("Shadows Fix 0: Target Alpha Correction (CoD, Medal of Honor)", stereo.stereoRequireRtaCorrection, description = "Disable stereo displacement for draws using target alpha correction, such as CoD and Medal of Honor shadows. With the improved packed renderer enabled, render mono draws in both eyes. Works independently of Shadows Fix 1.", field = "stereoRequireRtaCorrection") { update(stereo.copy(stereoRequireRtaCorrection = it)) }
        }
        CompositionLocalProvider(LocalSettingEnabled provides (stereo.stereoMode != "Off")) {
            ToggleRow("Shadows Fix 1: Fix Stencil Shadows (Tekken 5, MGS 3, MK)", stereo.stereoFixStencilShadows1, description = "Disable stereo displacement for stencil shadow passes in Tekken 5, MGS 3, and MK. With the improved packed renderer enabled, render mono draws in both eyes.", field = "stereoFixStencilShadows1") { update(stereo.copy(stereoFixStencilShadows1 = it)) }
        }
        CompositionLocalProvider(LocalSettingEnabled provides (stereo.stereoMode != "Off")) {
            ToggleRow("Shadows Fix 2: Alternate Stencil Shadows (Flatout)", stereo.stereoFixStencilShadows2, description = "Keep untextured, destination-alpha-tested offscreen shadow masks at screen depth, as in FlatOut 2. Preserve stereo depth for scene geometry and depth passes. With the improved packed renderer enabled, render masks in both eyes. Enable per game as needed.", field = "stereoFixStencilShadows2") { update(stereo.copy(stereoFixStencilShadows2 = it)) }
        }
        CompositionLocalProvider(LocalSettingEnabled provides (stereo.stereoMode != "Off")) {
            ToggleRow("Shadows Fix 3: Fix Stencil Shadows (God of War)", stereo.stereoFixStencilShadows3, description = "Alternate stencil shadow fix for God of War.", field = "stereoFixStencilShadows3") { update(stereo.copy(stereoFixStencilShadows3 = it)) }
        }
        CompositionLocalProvider(LocalSettingEnabled provides (stereo.stereoMode != "Off")) {
            ToggleRow("Shadows Fix 4: Correct Inverted Depth Shadows", stereo.stereoFixStencilShadows4, description = "Correct stereo depth for alpha-only shadows that use inverted 24-bit depth, as in Jak II.", field = "stereoFixStencilShadows4") { update(stereo.copy(stereoFixStencilShadows4 = it)) }
        }
        CompositionLocalProvider(LocalSettingEnabled provides (stereo.stereoMode != "Off")) {
            ToggleRow("PostFX Overlay Fix 1: Reject Region Rect", stereo.stereoRejectRegionRect, description = "PostFX Overlay Fix 1: Reject Region Rect", field = "stereoRejectRegionRect") { update(stereo.copy(stereoRejectRegionRect = it)) }
        }
        CompositionLocalProvider(LocalSettingEnabled provides (stereo.stereoMode != "Off")) {
            ToggleRow("PostFX Overlay Fix 2: Reject TFX Decal", stereo.stereoRejectTfxDecal, description = "PostFX Overlay Fix 2: Reject TFX Decal", field = "stereoRejectTfxDecal") { update(stereo.copy(stereoRejectTfxDecal = it)) }
        }
        Text("Use the session menu to open the stereo overlay or cycle convergence.")
    }
}
