// SPDX-License-Identifier: GPL-3.0+
package com.armsx2.config

import org.json.JSONObject
import org.junit.Assert.*
import org.junit.Test

class StereoscopySettingsTest {
    @Test fun defaultsMatchPcsx2AndExcludeDebugRendering() {
        val settings = Settings()
        assertEquals("Half SBS (Side-by-Side)", settings.stereoscopy.stereoMode)
        assertTrue(settings.stereoscopy.stereoPackedEnable)
        assertEquals(3, settings.stereoscopy.stereoSbsRemapFix)
        assertEquals(41, StereoscopySettings.fields.size)
        assertFalse(StereoscopySettings.nativeKeys.any { it.contains("Debug") || it.contains("Universal") })
    }

    @Test fun everyStereoFieldSurvivesJsonIniAndSparseOverrides() {
        val base = Settings()
        val all = JSONObject().also { base.stereoscopy.writeJson(it) }
        for (key in StereoscopySettings.fields) {
            val value = when (val old = all.get(key)) {
                is Boolean -> !old
                is Number -> old.toDouble() + 1
                else -> if (key == "stereoMode") "Full TAB (Top-and-Bottom)" else "Right"
            }
            val changed = Settings.merge(base, JSONObject().put(key, value))
            assertNotEquals(key, base.stereoscopy, changed.stereoscopy)
            assertEquals(key, changed, Settings.fromJson(changed.toJson()))
            val delta = Settings.diff(base, changed)
            assertEquals(key, setOf(key), delta.keys().asSequence().toSet())
            assertEquals(key, changed, Settings.merge(base, delta))
            val emitted = linkedMapOf<String, String>()
            changed.stereoscopy.emitted { nativeKey, _, raw -> emitted["EmuCore/GS/$nativeKey"] = raw }
            assertEquals(key, changed.stereoscopy, base.readFromIni(emitted).stereoscopy)
        }
    }

    @Test fun nativeOverlayCommitsOnlyEditedKeysAndResetRemovesOverride() {
        val overrides = JSONObject().put("stereoConvergence", 60).put("audioVolume", 72)
        StereoscopyStore.mergeEdits(overrides,
            arrayOf("StereoConvergence", "StereoSwapEyes", "StereoDebugAction"),
            arrayOf(null, "true", "Skip"))
        assertFalse(overrides.has("stereoConvergence"))
        assertEquals(true, overrides.getBoolean("stereoSwapEyes"))
        assertEquals(72, overrides.getInt("audioVolume"))
        assertEquals(2, overrides.length())
        val effective = Settings.merge(Settings(), overrides)
        assertEquals(20.0f, effective.stereoscopy.stereoConvergence)
        assertTrue(effective.stereoscopy.stereoSwapEyes)
    }

    @Test fun gameInheritsUnchangedGlobalStereoFields() {
        val global = Settings(stereoscopy = StereoscopySettings(stereoSeparation = 35.0f))
        val game = Settings.merge(global, JSONObject().put("stereoConvergence", 90.0))
        assertEquals(35.0f, game.stereoscopy.stereoSeparation)
        assertEquals(90.0f, game.stereoscopy.stereoConvergence)
        assertEquals(setOf("stereoConvergence"), Settings.diff(global, game).keys().asSequence().toSet())
    }

    @Test fun displayXRSelectionSurvivesGameOverridesAndNativeCommits() {
        val global = Settings(stereoscopy = StereoscopySettings(stereoMode = "DisplayXR"))
        assertEquals("DisplayXR", Settings.fromJson(global.toJson()).stereoscopy.stereoMode)
        val game = Settings.merge(global, JSONObject().put("stereoMode", "Off"))
        assertEquals("Off", game.stereoscopy.stereoMode)
        val changes = JSONObject().put("stereoMode", "Off").put("audioVolume", 72)
        StereoscopyStore.mergeEdits(changes, arrayOf("StereoMode"), arrayOf("DisplayXR"))
        assertEquals("DisplayXR", Settings.merge(global, changes).stereoscopy.stereoMode)
        StereoscopyStore.mergeEdits(changes, arrayOf("StereoMode"), arrayOf(null))
        assertFalse(changes.has("stereoMode"))
        assertEquals("DisplayXR", Settings.merge(global, changes).stereoscopy.stereoMode)
        val ini = linkedMapOf<String, String>()
        global.stereoscopy.emitted { key, _, value -> ini["EmuCore/GS/$key"] = value }
        assertEquals("DisplayXR", Settings().readFromIni(ini).stereoscopy.stereoMode)
    }

    @Test fun metaSelectionSurvivesPersistenceAndGameOverrides() {
        val global = Settings(stereoscopy = StereoscopySettings(stereoMode = "meta"))
        assertEquals("meta", Settings.fromJson(global.toJson()).stereoscopy.stereoMode)
        val perGame = Settings.merge(global, JSONObject().put("stereoMode", "Off"))
        assertEquals("Off", perGame.stereoscopy.stereoMode)
        assertEquals("meta", global.stereoscopy.stereoMode)
        val ini = linkedMapOf<String, String>()
        global.stereoscopy.emitted { key, _, raw -> ini["EmuCore/GS/$key"] = raw }
        assertEquals("meta", Settings().readFromIni(ini).stereoscopy.stereoMode)
        val edits = JSONObject().put("stereoMode", "Off")
        StereoscopyStore.mergeEdits(edits, arrayOf("StereoMode"), arrayOf("meta"))
        assertEquals("meta", edits.getString("stereoMode"))
        StereoscopyStore.mergeEdits(edits, arrayOf("StereoMode"), arrayOf(null))
        assertEquals("meta", Settings.merge(global, edits).stereoscopy.stereoMode)
    }

    @Test fun convergenceBoundariesReachNativeIniWithoutChangingSeparation() {
        val base = Settings(stereoscopy = StereoscopySettings(stereoSeparation = 37.0f))
        for (value in listOf(0.0f, 20.0f, 80.0f, 1000.0f)) {
            val changed = base.copy(stereoscopy = base.stereoscopy.copy(stereoConvergence = value))
            val persisted = Settings.fromJson(changed.toJson())
            val ini = linkedMapOf<String, String>()
            persisted.stereoscopy.emitted { key, _, raw -> ini["EmuCore/GS/$key"] = raw }
            val restored = base.readFromIni(ini)
            assertEquals(value, restored.stereoscopy.stereoConvergence)
            assertEquals(37.0f, restored.stereoscopy.stereoSeparation)
            assertEquals(value, Settings.merge(base, Settings.diff(base, changed)).stereoscopy.stereoConvergence)
        }
    }
}
