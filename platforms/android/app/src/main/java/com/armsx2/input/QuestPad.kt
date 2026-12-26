// SPDX-License-Identifier: GPL-3.0+
package com.armsx2.input

import android.os.Build
import android.view.InputDevice
import android.view.KeyEvent

/** Horizon OS exposes both Touch controllers as one Android pad in Gamepad mode. */
internal enum class QuestPad {
    OTHER, TOUCH, PLACEHOLDER;

    companion object {
        val onQuest = Build.VERSION.SDK_INT >= 29 && Build.MANUFACTURER in setOf("Oculus", "Meta") &&
            Build.MODEL.startsWith("Quest")

        fun of(device: InputDevice?): QuestPad {
            if (!onQuest || Build.VERSION.SDK_INT < 29 || device == null) return OTHER
            return classify(device.name, device.isExternal, device.supportsSource(InputDevice.SOURCE_GAMEPAD),
                device.supportsSource(InputDevice.SOURCE_JOYSTICK))
        }

        // Android Generic.kl gamepad codes, only for missing key layout entries.
        fun button(scanCode: Int): Int = when (scanCode) {
            304 -> KeyEvent.KEYCODE_BUTTON_A
            305 -> KeyEvent.KEYCODE_BUTTON_B
            307 -> KeyEvent.KEYCODE_BUTTON_X
            308 -> KeyEvent.KEYCODE_BUTTON_Y
            310 -> KeyEvent.KEYCODE_BUTTON_L1
            311 -> KeyEvent.KEYCODE_BUTTON_R1
            312 -> KeyEvent.KEYCODE_BUTTON_L2
            313 -> KeyEvent.KEYCODE_BUTTON_R2
            else -> KeyEvent.KEYCODE_UNKNOWN
        }

        // Same unnamed devices observed by SDL on Quest. Leave named Bluetooth pads alone.
        fun classify(name: String, external: Boolean, gamepad: Boolean, joystick: Boolean): QuestPad = when {
            !name.startsWith("Device 0x") -> OTHER
            external && gamepad -> TOUCH
            !external && joystick && !gamepad -> PLACEHOLDER
            else -> OTHER
        }
    }
}
