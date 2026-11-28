// SPDX-License-Identifier: GPL-3.0+
package com.armsx2.runtime

import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.setValue

/** UI-thread snapshot; desired output settings remain in ConfigStore. */
object DisplayXRState {
    var status by mutableStateOf(0)
        private set
    var reason by mutableStateOf("")
        private set
    var usable by mutableStateOf(false)
        private set
    val runtimeAvailable get() = status == 3
    fun update(nextStatus: Int, nextReason: String, nextUsable: Boolean) {
        status = nextStatus
        reason = nextReason
        usable = nextUsable
    }
}
