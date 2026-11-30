// SPDX-License-Identifier: GPL-3.0+
package com.armsx2.runtime

import android.content.Context
import android.graphics.Color
import android.graphics.drawable.ColorDrawable
import android.os.Handler
import android.os.Looper
import android.os.SystemClock
import android.view.Surface
import android.view.View
import com.armsx2.config.ConfigStore
import kr.co.iefriends.pcsx2.NativeApp
import metavrx.os.HorizonOsDetector
import metavrx.os.MetaVrOsSdkVersion
import java.io.File

/** Owns Meta composition metadata; the normal Android Surface remains the render target. */
class MetaStereoSupport(private val surface: EmulationSurface) {
    private val handler = Handler(Looper.getMainLooper())
    private var closed = false
    private var foreground = false
    private var gameplay = false
    private var alive = false
    private var failed = false
    private var disabled = false
    private var failure = ""
    private var output = MetaStereoPolicy.Output(0, 0, true, false)
    private var applied: MetaStereoPolicy.Output? = null
    private var pending: MetaStereoPolicy.Output? = null
    private var generation = 0L
    private var configured = false
    private var submitted = false
    private var startedAt = 0L
    private var refreshing = false
    private val poll = Runnable { refresh() }
    private val blackout = ColorDrawable(Color.BLACK)

    init {
        current = this
        surface.metaStereo = this
        publishEnvironment()
    }

    fun setForeground(value: Boolean) {
        foreground = value
        publishEnvironment()
        refresh()
    }

    fun setGameplay(value: Boolean) {
        if (gameplay != value) {
            gameplay = value
            publishEnvironment()
        }
        // The same view can host the next game without a layout change. Resolve
        // its per-game scaler/resolution again even if the VM is still active.
        surface.applyOutputScale()
        refresh()
    }

    fun surfaceCreated() {
        alive = true
        applied = null
        publishEnvironment()
        refresh()
    }

    fun surfaceDestroyed() {
        alive = false
        pending = null
        applied = null
        MetaStereoState.active = false
        if (current === this) nativeDestroySurface()
    }

    /** Returns true when this controller owns the resize and native window handoff. */
    fun setOutputSize(width: Int, height: Int, fromLayout: Boolean): Boolean {
        output = MetaStereoPolicy.Output(width, height, fromLayout, false)
        if (!MetaStereoState.supported || disabled) return false
        refresh()
        return true
    }

    fun surfaceChanged(): Boolean {
        if (!MetaStereoState.supported || disabled) return false
        refresh()
        return true
    }

    private fun publishEnvironment() {
        if (closed || current !== this) return
        nativeEnvironment(MetaStereoState.detected, MetaStereoState.supported && !failed,
            foreground, gameplay, alive, failure)
    }

    private fun refresh() {
        // setStereoComposition/setFixedSize can synchronously invoke callbacks.
        // Let the outer update finish, then process their latest state on the poll.
        if (refreshing) return
        refreshing = true
        try {
            refreshSurface()
        } finally {
            refreshing = false
        }
    }

    private fun refreshSurface() {
        handler.removeCallbacks(poll)
        if (closed || current !== this || !MetaStereoState.supported || disabled) return
        if (alive && output.width > 0 && output.height > 0) {
            val target = output.copy(stereo = nativeDesiredStereo())
            if (pending != target && applied != target) {
                pending = target
                generation = nativeBeginTransition()
                configured = false
                submitted = false
                startedAt = SystemClock.uptimeMillis()
                // Cover the old queued buffer while its interpretation changes.
                blackout.setBounds(0, 0, surface.width, surface.height)
                surface.overlay.add(blackout)
                MetaStereoState.active = false
            } else if (pending != null && pending != target) {
                // A user can reverse a setting before the preceding transition commits.
                pending = target
                generation = nativeBeginTransition()
                configured = false
                submitted = false
                startedAt = SystemClock.uptimeMillis()
            }
            val request = pending
            val requestGeneration = generation
            if (request != null && nativeQuiesced(requestGeneration)) {
                if (!configured) {
                    // Surface callbacks can be synchronous with the size request.
                    configured = true
                    try {
                        MetaStereoApi.setStereo(surface, request.stereo)
                        if (request.fromLayout) surface.holder.setSizeFromLayout()
                        else surface.holder.setFixedSize(request.width, request.height)
                    } catch (error: LinkageError) {
                        fail(error, request.stereo)
                    } catch (error: RuntimeException) {
                        fail(error, request.stereo)
                    }
                }
                if (pending == request && generation == requestGeneration && alive &&
                    configured && !submitted && surface.holder.surface.isValid) {
                    val size = nativeBufferSize(surface.holder.surface)
                    val width = (size ushr 32).toInt()
                    val height = size.toInt()
                    if (request.matchesBuffer(width, height)) {
                        // This posts the window update before the commit onto the CPU queue.
                        NativeApp.onNativeSurfaceChanged(surface.holder.surface, width, height)
                        nativeCommitTransition(requestGeneration, request.stereo)
                        submitted = true
                    }
                }
                if (pending == request && generation == requestGeneration &&
                    submitted && nativeCommitted(requestGeneration)) {
                    applied = request
                    pending = null
                    surface.overlay.remove(blackout)
                    MetaStereoState.active = request.stereo
                }
            }
            if (pending != null && SystemClock.uptimeMillis() - startedAt > TRANSITION_TIMEOUT_MS) {
                fail(IllegalStateException("Timed out configuring the stereo surface"), pending?.stereo == true)
            }
        }
        MetaStereoState.reason = nativeReason()
        if (!disabled) handler.postDelayed(poll, if (pending != null) 16L else 100L)
    }

    private fun fail(error: Throwable, stereo: Boolean) {
        failure = "Meta stereo unavailable: ${error.message ?: error.javaClass.simpleName}. Continuing in 2D."
        failed = true
        publishEnvironment()
        // Invalidate this request. The next poll performs an ordered mono transition.
        pending = null
        applied = null
        configured = false
        if (!stereo) {
            // If even restoring MONO fails, discard the SurfaceControl carrying
            // the old metadata. A new ordinary SurfaceView surface is mono.
            disabled = true
            surfaceDestroyed()
            surface.visibility = View.INVISIBLE
            surface.holder.setSizeFromLayout()
            handler.post {
                if (!closed) {
                    surface.visibility = View.VISIBLE
                    surface.applyOutputScale()
                    surface.overlay.remove(blackout)
                }
            }
        }
    }

    fun close() {
        if (closed) return
        surfaceDestroyed()
        closed = true
        handler.removeCallbacks(poll)
        surface.metaStereo = null
        if (current === this) current = null
    }

    companion object {
        private const val TRANSITION_TIMEOUT_MS = 10000L
        private var current: MetaStereoSupport? = null

        fun detect(context: Context) {
            try {
                MetaStereoState.detected = HorizonOsDetector.isOnHorizonOs(context)
                MetaStereoState.supported = MetaStereoState.detected && MetaVrOsSdkVersion.isAtOrAbove(207)
            } catch (_: LinkageError) {
                MetaStereoState.supported = false
            } catch (_: RuntimeException) {
                MetaStereoState.supported = false
            }
        }

        /** After reused-folder recovery, before native settings are loaded. */
        fun initializeDefault(context: Context) {
            val marker = File(context.noBackupFilesDir, "meta-stereo-initialized")
            if (!MetaStereoPolicy.shouldInitialize(MetaStereoState.detected, marker.exists())) return
            synchronized(ConfigStore) {
                val global = ConfigStore.loadGlobal()
                ConfigStore.saveGlobal(global.copy(stereoscopy = global.stereoscopy.copy(stereoMode = "meta")))
                marker.writeText("1\n")
            }
        }

        fun refreshCurrent() { current?.handler?.post { current?.refresh() } }

        @JvmStatic private external fun nativeEnvironment(detected: Boolean, supported: Boolean,
            foreground: Boolean, gameplay: Boolean, surface: Boolean, failure: String)
        @JvmStatic private external fun nativeDesiredStereo(): Boolean
        @JvmStatic private external fun nativeReason(): String
        @JvmStatic private external fun nativeBeginTransition(): Long
        @JvmStatic private external fun nativeQuiesced(generation: Long): Boolean
        @JvmStatic private external fun nativeCommitTransition(generation: Long, stereo: Boolean)
        @JvmStatic private external fun nativeCommitted(generation: Long): Boolean
        @JvmStatic private external fun nativeDestroySurface()
        @JvmStatic private external fun nativeBufferSize(surface: Surface): Long
    }
}
