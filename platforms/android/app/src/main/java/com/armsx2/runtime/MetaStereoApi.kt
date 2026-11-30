// SPDX-License-Identifier: GPL-3.0+
package com.armsx2.runtime

import android.view.SurfaceView
import androidx.annotation.DoNotInline
import androidx.annotation.Keep
import metavr.view.SurfaceControlExt
import metavr.view.SurfaceViewExt

/** Loaded only after the runtime capability check. Kept isolated by R8 rules. */
@Keep
internal object MetaStereoApi {
    @DoNotInline
    fun setStereo(surface: SurfaceView, stereo: Boolean) {
        SurfaceViewExt.setStereoComposition(surface, if (stereo)
            SurfaceControlExt.STEREO_COMPOSITION_SIDE_BY_SIDE else SurfaceControlExt.STEREO_COMPOSITION_MONO)
    }
}
