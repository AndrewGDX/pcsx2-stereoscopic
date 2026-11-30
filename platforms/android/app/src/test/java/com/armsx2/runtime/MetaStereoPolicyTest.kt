// SPDX-License-Identifier: GPL-3.0+
package com.armsx2.runtime

import org.junit.Assert.*
import org.junit.Test

class MetaStereoPolicyTest {
    @Test fun questDefaultIsOnlySeededOnceAndDoesNotChangePhones() {
        assertTrue(MetaStereoPolicy.shouldInitialize(true, false))
        assertFalse(MetaStereoPolicy.shouldInitialize(true, true))
        assertFalse(MetaStereoPolicy.shouldInitialize(false, false))
        assertFalse(MetaStereoPolicy.shouldInitialize(false, true))
    }

    @Test fun stereoBufferUsesFullPerEyeResolutionWithoutDoublingHolderRequests() {
        for (fromLayout in listOf(false, true)) {
            val stereo = MetaStereoPolicy.Output(1280, 720, fromLayout, true)
            assertEquals(1280, stereo.width)
            assertEquals(2560, stereo.bufferWidth)
            assertTrue(stereo.matchesBuffer(2560, 720))
            assertFalse(stereo.matchesBuffer(1280, 720))
            assertFalse(stereo.matchesBuffer(5120, 720))
            assertFalse(stereo.matchesBuffer(2560, 1440))
            val mono = stereo.copy(stereo = false)
            assertTrue(mono.matchesBuffer(1280, 720))
            assertFalse(mono.matchesBuffer(2560, 720))
        }
    }

    @Test fun resizedOrScaledSurfaceRejectsOldBuffer() {
        val initial = MetaStereoPolicy.Output(1920, 1080, true, true)
        val resized = initial.copy(width = 1280, height = 720)
        assertFalse(resized.matchesBuffer(initial.bufferWidth, initial.height))
        assertTrue(resized.matchesBuffer(2560, 720))
        val scaled = resized.copy(width = 796, height = 448, fromLayout = false)
        assertTrue(scaled.matchesBuffer(1592, 448))
    }

    @Test fun deviceModeChoicesPreserveAllOrdinaryOutputsAndUnavailableSelections() {
        val ordinary = MetaStereoPolicy.modeChoices(false, false, "Off")
        assertEquals(5, ordinary.size)
        assertEquals(listOf("meta") + ordinary, MetaStereoPolicy.modeChoices(true, false, "Off"))
        assertEquals(listOf("DisplayXR") + ordinary, MetaStereoPolicy.modeChoices(false, true, "Off"))
        assertEquals(listOf("meta", "DisplayXR") + ordinary, MetaStereoPolicy.modeChoices(true, true, "Off"))
        assertEquals(listOf("meta") + ordinary, MetaStereoPolicy.modeChoices(false, false, "meta"))
        assertEquals(listOf("DisplayXR") + ordinary, MetaStereoPolicy.modeChoices(false, false, "DisplayXR"))
    }
}
