// SPDX-License-Identifier: GPL-3.0+
package com.armsx2.config

import org.json.JSONObject

/** PCSX2 stereoscopy settings, excluding Debug Rendering. */
data class StereoscopySettings(
    val stereoMode: String = "Half SBS (Side-by-Side)",
    val stereoDominantEye: String = "No (default)",
    val stereoSwapEyes: Boolean = false,
    val stereoSeparation: Float = 20.0f,
    val stereoConvergence: Float = 20.0f,
    val stereoUiDetectMode: Int = 2,
    val stereoUiDepth: Float = 0.0f,
    val stereoUiSecondLayerDepth: Float = 0.0f,
    val stereoUiDetectThreshold: Int = 80,
    val stereoRejectZTestAlways: Boolean = false,
    val stereoStencilRequireZTestGequal: Boolean = false,
    val stereoRequireZVaries: Boolean = false,
    val stereoRejectFixedQ: Boolean = false,
    val stereoUiDetectSkyDepth: Boolean = false,
    val stereoUiDetectFst: Boolean = false,
    val stereoUiDetectFullscreenDrawArea: Boolean = false,
    val stereoUiDetectFullscreenSprite: Boolean = false,
    val stereoUiSecondLayerSelector1: Boolean = false,
    val stereoUiSecondLayerSelector2: Boolean = false,
    val stereoUiSecondLayerSelector3: Boolean = false,
    val stereoUiSecondLayerSelector4: Boolean = false,
    val stereoUiSecondLayerSelector5: Boolean = false,
    val stereoPackedEnable: Boolean = true,
    val stereoPackedIntegerReads: Boolean = true,
    val stereoPackedMonoFullscreen: Boolean = true,
    val stereoPackedEffectDepthFix: Boolean = false,
    val stereoDisableCorrectSbsFramebufferSize: Boolean = false,
    val stereoSbsRemapMono: Boolean = false,
    val stereoProjectionDepth: Boolean = false,
    val stereoFeedbackLoopFix: Int = 0,
    val stereoSbsRemapFix: Int = 3,
    val stereoCloseDepthFix: Boolean = false,
    val stereoSkyFix: Boolean = false,
    val stereoRequireRtaCorrection: Boolean = false,
    val stereoFixStencilShadows1: Boolean = false,
    val stereoFixStencilShadows2: Boolean = false,
    val stereoFixStencilShadows3: Boolean = false,
    val stereoFixStencilShadows4: Boolean = false,
    val stereoRejectRegionRect: Boolean = false,
    val stereoRejectTfxDecal: Boolean = false,
    val stereoConvergenceCycleValues: String = "10, 20, 30, 60, 120",
) {
    fun writeJson(json: JSONObject) {
        json.put("stereoMode", stereoMode)
        json.put("stereoDominantEye", stereoDominantEye)
        json.put("stereoSwapEyes", stereoSwapEyes)
        json.put("stereoSeparation", stereoSeparation)
        json.put("stereoConvergence", stereoConvergence)
        json.put("stereoUiDetectMode", stereoUiDetectMode)
        json.put("stereoUiDepth", stereoUiDepth)
        json.put("stereoUiSecondLayerDepth", stereoUiSecondLayerDepth)
        json.put("stereoUiDetectThreshold", stereoUiDetectThreshold)
        json.put("stereoRejectZTestAlways", stereoRejectZTestAlways)
        json.put("stereoStencilRequireZTestGequal", stereoStencilRequireZTestGequal)
        json.put("stereoRequireZVaries", stereoRequireZVaries)
        json.put("stereoRejectFixedQ", stereoRejectFixedQ)
        json.put("stereoUiDetectSkyDepth", stereoUiDetectSkyDepth)
        json.put("stereoUiDetectFst", stereoUiDetectFst)
        json.put("stereoUiDetectFullscreenDrawArea", stereoUiDetectFullscreenDrawArea)
        json.put("stereoUiDetectFullscreenSprite", stereoUiDetectFullscreenSprite)
        json.put("stereoUiSecondLayerSelector1", stereoUiSecondLayerSelector1)
        json.put("stereoUiSecondLayerSelector2", stereoUiSecondLayerSelector2)
        json.put("stereoUiSecondLayerSelector3", stereoUiSecondLayerSelector3)
        json.put("stereoUiSecondLayerSelector4", stereoUiSecondLayerSelector4)
        json.put("stereoUiSecondLayerSelector5", stereoUiSecondLayerSelector5)
        json.put("stereoPackedEnable", stereoPackedEnable)
        json.put("stereoPackedIntegerReads", stereoPackedIntegerReads)
        json.put("stereoPackedMonoFullscreen", stereoPackedMonoFullscreen)
        json.put("stereoPackedEffectDepthFix", stereoPackedEffectDepthFix)
        json.put("stereoDisableCorrectSbsFramebufferSize", stereoDisableCorrectSbsFramebufferSize)
        json.put("stereoSbsRemapMono", stereoSbsRemapMono)
        json.put("stereoProjectionDepth", stereoProjectionDepth)
        json.put("stereoFeedbackLoopFix", stereoFeedbackLoopFix)
        json.put("stereoSbsRemapFix", stereoSbsRemapFix)
        json.put("stereoCloseDepthFix", stereoCloseDepthFix)
        json.put("stereoSkyFix", stereoSkyFix)
        json.put("stereoRequireRtaCorrection", stereoRequireRtaCorrection)
        json.put("stereoFixStencilShadows1", stereoFixStencilShadows1)
        json.put("stereoFixStencilShadows2", stereoFixStencilShadows2)
        json.put("stereoFixStencilShadows3", stereoFixStencilShadows3)
        json.put("stereoFixStencilShadows4", stereoFixStencilShadows4)
        json.put("stereoRejectRegionRect", stereoRejectRegionRect)
        json.put("stereoRejectTfxDecal", stereoRejectTfxDecal)
        json.put("stereoConvergenceCycleValues", stereoConvergenceCycleValues)
    }

    fun emitted(put: (String, String, String) -> Unit) {
        put("StereoMode", "string", stereoMode.toString())
        put("StereoDominantEye", "string", stereoDominantEye.toString())
        put("StereoSwapEyes", "bool", stereoSwapEyes.toString())
        put("StereoSeparation", "float", stereoSeparation.toString())
        put("StereoConvergence", "float", stereoConvergence.toString())
        put("StereoUiDetectMode", "int", stereoUiDetectMode.toString())
        put("StereoUiDepth", "float", stereoUiDepth.toString())
        put("StereoUiSecondLayerDepth", "float", stereoUiSecondLayerDepth.toString())
        put("StereoUiDetectThreshold", "int", stereoUiDetectThreshold.toString())
        put("StereoRejectZTestAlways", "bool", stereoRejectZTestAlways.toString())
        put("StereoStencilRequireZTestGequal", "bool", stereoStencilRequireZTestGequal.toString())
        put("StereoRequireZVaries", "bool", stereoRequireZVaries.toString())
        put("StereoRejectFixedQ", "bool", stereoRejectFixedQ.toString())
        put("StereoUiDetectSkyDepth", "bool", stereoUiDetectSkyDepth.toString())
        put("StereoUiDetectFst", "bool", stereoUiDetectFst.toString())
        put("StereoUiDetectFullscreenDrawArea", "bool", stereoUiDetectFullscreenDrawArea.toString())
        put("StereoUiDetectFullscreenSprite", "bool", stereoUiDetectFullscreenSprite.toString())
        put("StereoUiSecondLayerSelector1", "bool", stereoUiSecondLayerSelector1.toString())
        put("StereoUiSecondLayerSelector2", "bool", stereoUiSecondLayerSelector2.toString())
        put("StereoUiSecondLayerSelector3", "bool", stereoUiSecondLayerSelector3.toString())
        put("StereoUiSecondLayerSelector4", "bool", stereoUiSecondLayerSelector4.toString())
        put("StereoUiSecondLayerSelector5", "bool", stereoUiSecondLayerSelector5.toString())
        put("StereoPackedEnable", "bool", stereoPackedEnable.toString())
        put("StereoPackedIntegerReads", "bool", stereoPackedIntegerReads.toString())
        put("StereoPackedMonoFullscreen", "bool", stereoPackedMonoFullscreen.toString())
        put("StereoPackedEffectDepthFix", "bool", stereoPackedEffectDepthFix.toString())
        put("StereoDisableCorrectSbsFramebufferSize", "bool", stereoDisableCorrectSbsFramebufferSize.toString())
        put("StereoSbsRemapMono", "bool", stereoSbsRemapMono.toString())
        put("StereoProjectionDepth", "bool", stereoProjectionDepth.toString())
        put("StereoFeedbackLoopFix", "int", stereoFeedbackLoopFix.toString())
        put("StereoSbsRemapFix", "int", stereoSbsRemapFix.toString())
        put("StereoCloseDepthFix", "bool", stereoCloseDepthFix.toString())
        put("StereoSkyFix", "bool", stereoSkyFix.toString())
        put("StereoRequireRtaCorrection", "bool", stereoRequireRtaCorrection.toString())
        put("StereoFixStencilShadows1", "bool", stereoFixStencilShadows1.toString())
        put("StereoFixStencilShadows2", "bool", stereoFixStencilShadows2.toString())
        put("StereoFixStencilShadows3", "bool", stereoFixStencilShadows3.toString())
        put("StereoFixStencilShadows4", "bool", stereoFixStencilShadows4.toString())
        put("StereoRejectRegionRect", "bool", stereoRejectRegionRect.toString())
        put("StereoRejectTfxDecal", "bool", stereoRejectTfxDecal.toString())
        put("StereoConvergenceCycleValues", "string", stereoConvergenceCycleValues.toString())
    }

    companion object {
        val fields = listOf("stereoMode", "stereoDominantEye", "stereoSwapEyes", "stereoSeparation", "stereoConvergence", "stereoUiDetectMode", "stereoUiDepth", "stereoUiSecondLayerDepth", "stereoUiDetectThreshold", "stereoRejectZTestAlways", "stereoStencilRequireZTestGequal", "stereoRequireZVaries", "stereoRejectFixedQ", "stereoUiDetectSkyDepth", "stereoUiDetectFst", "stereoUiDetectFullscreenDrawArea", "stereoUiDetectFullscreenSprite", "stereoUiSecondLayerSelector1", "stereoUiSecondLayerSelector2", "stereoUiSecondLayerSelector3", "stereoUiSecondLayerSelector4", "stereoUiSecondLayerSelector5", "stereoPackedEnable", "stereoPackedIntegerReads", "stereoPackedMonoFullscreen", "stereoPackedEffectDepthFix", "stereoDisableCorrectSbsFramebufferSize", "stereoSbsRemapMono", "stereoProjectionDepth", "stereoFeedbackLoopFix", "stereoSbsRemapFix", "stereoCloseDepthFix", "stereoSkyFix", "stereoRequireRtaCorrection", "stereoFixStencilShadows1", "stereoFixStencilShadows2", "stereoFixStencilShadows3", "stereoFixStencilShadows4", "stereoRejectRegionRect", "stereoRejectTfxDecal", "stereoConvergenceCycleValues")
        val nativeKeys = listOf("StereoMode", "StereoDominantEye", "StereoSwapEyes", "StereoSeparation", "StereoConvergence", "StereoUiDetectMode", "StereoUiDepth", "StereoUiSecondLayerDepth", "StereoUiDetectThreshold", "StereoRejectZTestAlways", "StereoStencilRequireZTestGequal", "StereoRequireZVaries", "StereoRejectFixedQ", "StereoUiDetectSkyDepth", "StereoUiDetectFst", "StereoUiDetectFullscreenDrawArea", "StereoUiDetectFullscreenSprite", "StereoUiSecondLayerSelector1", "StereoUiSecondLayerSelector2", "StereoUiSecondLayerSelector3", "StereoUiSecondLayerSelector4", "StereoUiSecondLayerSelector5", "StereoPackedEnable", "StereoPackedIntegerReads", "StereoPackedMonoFullscreen", "StereoPackedEffectDepthFix", "StereoDisableCorrectSbsFramebufferSize", "StereoSbsRemapMono", "StereoProjectionDepth", "StereoFeedbackLoopFix", "StereoSbsRemapFix", "StereoCloseDepthFix", "StereoSkyFix", "StereoRequireRtaCorrection", "StereoFixStencilShadows1", "StereoFixStencilShadows2", "StereoFixStencilShadows3", "StereoFixStencilShadows4", "StereoRejectRegionRect", "StereoRejectTfxDecal", "StereoConvergenceCycleValues")

        fun fromJson(json: JSONObject, defaults: StereoscopySettings = StereoscopySettings()) = StereoscopySettings(
            stereoMode = json.optString("stereoMode", defaults.stereoMode),
            stereoDominantEye = json.optString("stereoDominantEye", defaults.stereoDominantEye),
            stereoSwapEyes = json.optBoolean("stereoSwapEyes", defaults.stereoSwapEyes),
            stereoSeparation = json.optDouble("stereoSeparation", defaults.stereoSeparation.toDouble()).toFloat(),
            stereoConvergence = json.optDouble("stereoConvergence", defaults.stereoConvergence.toDouble()).toFloat(),
            stereoUiDetectMode = json.optInt("stereoUiDetectMode", defaults.stereoUiDetectMode),
            stereoUiDepth = json.optDouble("stereoUiDepth", defaults.stereoUiDepth.toDouble()).toFloat(),
            stereoUiSecondLayerDepth = json.optDouble("stereoUiSecondLayerDepth", defaults.stereoUiSecondLayerDepth.toDouble()).toFloat(),
            stereoUiDetectThreshold = json.optInt("stereoUiDetectThreshold", defaults.stereoUiDetectThreshold),
            stereoRejectZTestAlways = json.optBoolean("stereoRejectZTestAlways", defaults.stereoRejectZTestAlways),
            stereoStencilRequireZTestGequal = json.optBoolean("stereoStencilRequireZTestGequal", defaults.stereoStencilRequireZTestGequal),
            stereoRequireZVaries = json.optBoolean("stereoRequireZVaries", defaults.stereoRequireZVaries),
            stereoRejectFixedQ = json.optBoolean("stereoRejectFixedQ", defaults.stereoRejectFixedQ),
            stereoUiDetectSkyDepth = json.optBoolean("stereoUiDetectSkyDepth", defaults.stereoUiDetectSkyDepth),
            stereoUiDetectFst = json.optBoolean("stereoUiDetectFst", defaults.stereoUiDetectFst),
            stereoUiDetectFullscreenDrawArea = json.optBoolean("stereoUiDetectFullscreenDrawArea", defaults.stereoUiDetectFullscreenDrawArea),
            stereoUiDetectFullscreenSprite = json.optBoolean("stereoUiDetectFullscreenSprite", defaults.stereoUiDetectFullscreenSprite),
            stereoUiSecondLayerSelector1 = json.optBoolean("stereoUiSecondLayerSelector1", defaults.stereoUiSecondLayerSelector1),
            stereoUiSecondLayerSelector2 = json.optBoolean("stereoUiSecondLayerSelector2", defaults.stereoUiSecondLayerSelector2),
            stereoUiSecondLayerSelector3 = json.optBoolean("stereoUiSecondLayerSelector3", defaults.stereoUiSecondLayerSelector3),
            stereoUiSecondLayerSelector4 = json.optBoolean("stereoUiSecondLayerSelector4", defaults.stereoUiSecondLayerSelector4),
            stereoUiSecondLayerSelector5 = json.optBoolean("stereoUiSecondLayerSelector5", defaults.stereoUiSecondLayerSelector5),
            stereoPackedEnable = json.optBoolean("stereoPackedEnable", defaults.stereoPackedEnable),
            stereoPackedIntegerReads = json.optBoolean("stereoPackedIntegerReads", defaults.stereoPackedIntegerReads),
            stereoPackedMonoFullscreen = json.optBoolean("stereoPackedMonoFullscreen", defaults.stereoPackedMonoFullscreen),
            stereoPackedEffectDepthFix = json.optBoolean("stereoPackedEffectDepthFix", defaults.stereoPackedEffectDepthFix),
            stereoDisableCorrectSbsFramebufferSize = json.optBoolean("stereoDisableCorrectSbsFramebufferSize", defaults.stereoDisableCorrectSbsFramebufferSize),
            stereoSbsRemapMono = json.optBoolean("stereoSbsRemapMono", defaults.stereoSbsRemapMono),
            stereoProjectionDepth = json.optBoolean("stereoProjectionDepth", defaults.stereoProjectionDepth),
            stereoFeedbackLoopFix = json.optInt("stereoFeedbackLoopFix", defaults.stereoFeedbackLoopFix),
            stereoSbsRemapFix = json.optInt("stereoSbsRemapFix", defaults.stereoSbsRemapFix),
            stereoCloseDepthFix = json.optBoolean("stereoCloseDepthFix", defaults.stereoCloseDepthFix),
            stereoSkyFix = json.optBoolean("stereoSkyFix", defaults.stereoSkyFix),
            stereoRequireRtaCorrection = json.optBoolean("stereoRequireRtaCorrection", defaults.stereoRequireRtaCorrection),
            stereoFixStencilShadows1 = json.optBoolean("stereoFixStencilShadows1", defaults.stereoFixStencilShadows1),
            stereoFixStencilShadows2 = json.optBoolean("stereoFixStencilShadows2", defaults.stereoFixStencilShadows2),
            stereoFixStencilShadows3 = json.optBoolean("stereoFixStencilShadows3", defaults.stereoFixStencilShadows3),
            stereoFixStencilShadows4 = json.optBoolean("stereoFixStencilShadows4", defaults.stereoFixStencilShadows4),
            stereoRejectRegionRect = json.optBoolean("stereoRejectRegionRect", defaults.stereoRejectRegionRect),
            stereoRejectTfxDecal = json.optBoolean("stereoRejectTfxDecal", defaults.stereoRejectTfxDecal),
            stereoConvergenceCycleValues = json.optString("stereoConvergenceCycleValues", defaults.stereoConvergenceCycleValues),
        )

        fun fromIni(ini: Map<String, String>, defaults: StereoscopySettings): StereoscopySettings {
            val values = JSONObject()
            nativeKeys.zip(fields).forEach { (key, field) ->
                val raw = ini["EmuCore/GS/$key"] ?: return@forEach
                values.put(field, when (field) {
                    "stereoSwapEyes", "stereoRejectZTestAlways", "stereoStencilRequireZTestGequal", "stereoRequireZVaries", "stereoRejectFixedQ", "stereoUiDetectSkyDepth", "stereoUiDetectFst", "stereoUiDetectFullscreenDrawArea", "stereoUiDetectFullscreenSprite", "stereoUiSecondLayerSelector1", "stereoUiSecondLayerSelector2", "stereoUiSecondLayerSelector3", "stereoUiSecondLayerSelector4", "stereoUiSecondLayerSelector5", "stereoPackedEnable", "stereoPackedIntegerReads", "stereoPackedMonoFullscreen", "stereoPackedEffectDepthFix", "stereoDisableCorrectSbsFramebufferSize", "stereoSbsRemapMono", "stereoProjectionDepth", "stereoCloseDepthFix", "stereoSkyFix", "stereoRequireRtaCorrection", "stereoFixStencilShadows1", "stereoFixStencilShadows2", "stereoFixStencilShadows3", "stereoFixStencilShadows4", "stereoRejectRegionRect", "stereoRejectTfxDecal" -> raw.toBooleanStrictOrNull() ?: if (raw == "1") true else if (raw == "0") false else null
                    "stereoUiDetectMode", "stereoUiDetectThreshold", "stereoFeedbackLoopFix", "stereoSbsRemapFix" -> raw.toIntOrNull()
                    "stereoSeparation", "stereoConvergence", "stereoUiDepth", "stereoUiSecondLayerDepth" -> raw.toDoubleOrNull()?.takeIf { it.isFinite() }
                    else -> raw
                })
            }
            return fromJson(values, defaults)
        }
    }
}
