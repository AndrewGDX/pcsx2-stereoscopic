// SPDX-License-Identifier: GPL-3.0+
package com.armsx2.runtime

import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.setValue

object MetaStereoState {
    var detected by mutableStateOf(false)
        internal set
    var supported by mutableStateOf(false)
        internal set
    var active by mutableStateOf(false)
        internal set
    var reason by mutableStateOf("Meta stereo requires Horizon OS API 207 or later. Continuing in 2D.")
        internal set
}
