// SPDX-License-Identifier: GPL-3.0+
package com.armsx2.input

import android.view.KeyEvent
import org.junit.Assert.assertEquals
import org.junit.Test

class QuestPadTest {
    @Test fun questGamepadModeAndIdleJoystickAreDistinct() {
        val name = "Device 0x0000"
        assertEquals(QuestPad.TOUCH, QuestPad.classify(name, external = true, gamepad = true, joystick = true))
        assertEquals(QuestPad.PLACEHOLDER, QuestPad.classify(name, external = false, gamepad = false, joystick = true))
        assertEquals(QuestPad.OTHER, QuestPad.classify(name, external = false, gamepad = false, joystick = false))
        assertEquals(QuestPad.OTHER, QuestPad.classify("Pro Controller", external = true, gamepad = true, joystick = true))
    }

    @Test fun gamepadModeUsesStandardAndroidButtons() {
        val defaults = ControllerMappings.actions.associate { it.id to it.defaultPhysicalKeyCode }
        val expected = mapOf(304 to "cross", 305 to "circle", 307 to "square", 308 to "triangle",
            310 to "l1", 311 to "r1", 312 to "l2", 313 to "r2")
        expected.forEach { (scanCode, button) ->
            assertEquals(defaults.getValue(button), QuestPad.button(scanCode))
        }
        for (scanCode in 544..547) assertEquals(KeyEvent.KEYCODE_UNKNOWN, QuestPad.button(scanCode))
    }
}
