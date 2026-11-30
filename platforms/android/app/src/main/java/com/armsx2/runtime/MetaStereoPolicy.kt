// SPDX-License-Identifier: GPL-3.0+
package com.armsx2.runtime

/** Android-independent decisions shared with the controller's JVM tests. */
internal object MetaStereoPolicy {
    fun shouldInitialize(detected: Boolean, initialized: Boolean) = detected && !initialized

    data class Output(val width: Int, val height: Int, val fromLayout: Boolean, val stereo: Boolean) {
        // The Meta API expands the SurfaceView's requested size. Never request this
        // encoded size from SurfaceHolder as well, or the width is doubled twice.
        val bufferWidth get() = width * if (stereo) 2 else 1
        fun matchesBuffer(width: Int, height: Int) = width == bufferWidth && height == this.height
    }

    fun modeChoices(detected: Boolean, displayxr: Boolean, selected: String): List<String> = buildList {
        if (detected || selected == "meta") add("meta")
        if (displayxr || selected == "DisplayXR") add("DisplayXR")
        addAll(listOf("Off", "Half SBS (Side-by-Side)", "Full SBS (Side-by-Side)",
            "Half TAB (Top-and-Bottom)", "Full TAB (Top-and-Bottom)"))
    }
}
