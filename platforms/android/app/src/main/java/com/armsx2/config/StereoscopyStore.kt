// SPDX-License-Identifier: GPL-3.0+
package com.armsx2.config

import android.os.Handler
import android.os.Looper
import com.armsx2.runtime.MainActivityRuntime
import com.armsx2.ui.InGameOverlay
import org.json.JSONObject

/** Mirrors native overlay commits into the Android store that regenerates game INIs. */
object StereoscopyStore {
    internal fun mergeEdits(target: JSONObject, keys: Array<String>, values: Array<String?>) {
        val defaults = JSONObject().also { StereoscopySettings().writeJson(it) }
        keys.zip(values).forEach { (key, raw) ->
            val index = StereoscopySettings.nativeKeys.indexOf(key)
            if (index < 0) return@forEach
            val field = StereoscopySettings.fields[index]
            if (raw == null) target.remove(field)
            else {
                val value: Any? = when (defaults.get(field)) {
                    is Boolean -> raw.toBooleanStrictOrNull()
                    is Number -> raw.toDoubleOrNull()?.takeIf { it.isFinite() }
                    else -> raw
                }
                if (value != null) target.put(field, value)
            }
        }
    }

    fun onCommitted(game: Boolean, identity: String, keys: Array<String>, values: Array<String?>) {
        synchronized(ConfigStore) {
            if (game && identity.isNotBlank()) {
                val overrides = ConfigStore.loadOverrides(identity) ?: JSONObject()
                mergeEdits(overrides, keys, values)
                ConfigStore.saveOverrides(identity, overrides)
            } else if (!game) {
                val global = ConfigStore.loadGlobal().toJson()
                mergeEdits(global, keys, values)
                ConfigStore.saveGlobal(Settings.fromJson(global))
            }
        }
        Handler(Looper.getMainLooper()).post {
            // Read the latest data here; queued UI updates must not revive an older commit.
            InGameOverlay.settingsState.value = ConfigStore.resolveForDisplay(InGameOverlay.currentSerial.value)
        }
    }
}
