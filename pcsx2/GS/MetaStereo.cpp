// SPDX-License-Identifier: GPL-3.0+

#include "GS/MetaStereo.h"
#include "GS/MetaStereoPolicy.h"
#include "GS/GS.h"
#include "Host.h"
#include "MTGS.h"
#include "common/Console.h"
#include "ImGui/ImGuiManager.h"

#include <android/native_window_jni.h>
#include <jni.h>
#include <mutex>

namespace
{
	std::mutex s_mutex;
	MetaStereoPolicy::Composition s_composition;
	bool s_detected = false, s_supported = false, s_foreground = false;
	bool s_gameplay = false, s_surface = false, s_selected = false, s_hardware = false;
	uint64_t s_committed = 0;
	std::string s_failure;

	void UpdateDesired()
	{
		s_composition.desired = s_supported && s_foreground && s_gameplay && s_surface && s_selected && s_hardware;
	}

	void ScheduleSettings()
	{
		Host::RunOnCPUThread([] {
			if (MTGS::IsOpen())
				MTGS::ApplySettings();
		});
	}
}

void MetaStereo_SetRendering(bool selected, bool hardware)
{
	std::lock_guard lock(s_mutex);
	s_selected = selected;
	s_hardware = hardware;
	UpdateDesired();
}

bool MetaStereo_Ready()
{
	std::lock_guard lock(s_mutex);
	return s_composition.Ready();
}

bool MetaStereo_CanPresent()
{
	std::lock_guard lock(s_mutex);
	// The standalone Android GS runner has no frontend environment. In the
	// windowed Meta app, never acquire an image after surface destruction.
	return s_composition.CanPresent(s_detected, s_surface);
}

bool MetaStereo_Detected()
{
	std::lock_guard lock(s_mutex);
	return s_detected;
}

std::string MetaStereo_GetReason()
{
	std::lock_guard lock(s_mutex);
	if (!s_failure.empty())
		return s_failure;
	if (!s_supported)
		return "Meta stereo requires Horizon OS API 207 or later. Continuing in 2D.";
	if (!s_gameplay)
		return "Meta stereo available. Start a game to enable depth.";
	if (!s_hardware)
		return "Meta stereo requires hardware rendering. Software rendering stays in 2D.";
	return s_composition.Ready() ? "Meta stereo active in the Android window." : "Meta stereo available; waiting for the game surface.";
}

extern "C" JNIEXPORT void JNICALL Java_com_armsx2_runtime_MetaStereoSupport_nativeEnvironment(
	JNIEnv* env, jclass, jboolean detected, jboolean supported, jboolean foreground,
	jboolean gameplay, jboolean surface, jstring failure)
{
	const char* message = failure ? env->GetStringUTFChars(failure, nullptr) : nullptr;
	bool report_failure;
	{
		std::lock_guard lock(s_mutex);
		s_detected = detected;
		s_supported = supported;
		s_foreground = foreground;
		s_gameplay = gameplay;
		s_surface = surface;
		report_failure = message && *message && s_failure != message;
		s_failure = message ? message : "";
		UpdateDesired();
	}
	if (report_failure)
		Console.WarningFmt("Meta: {}", message);
	if (message)
		env->ReleaseStringUTFChars(failure, message);
	ScheduleSettings();
}

extern "C" JNIEXPORT jboolean JNICALL Java_com_armsx2_runtime_MetaStereoSupport_nativeDesiredStereo(JNIEnv*, jclass)
{
	std::lock_guard lock(s_mutex);
	return s_composition.desired;
}

extern "C" JNIEXPORT jstring JNICALL Java_com_armsx2_runtime_MetaStereoSupport_nativeReason(JNIEnv* env, jclass)
{
	return env->NewStringUTF(MetaStereo_GetReason().c_str());
}

extern "C" JNIEXPORT jlong JNICALL Java_com_armsx2_runtime_MetaStereoSupport_nativeBeginTransition(JNIEnv*, jclass)
{
	uint64_t generation;
	{
		std::lock_guard lock(s_mutex);
		generation = s_composition.Begin();
	}
	// The UI never blocks waiting for the CPU/GS. All MTGS producers stay on
	// the CPU thread, and composition is changed only after this drain finishes.
	Host::RunOnCPUThread([generation] {
		auto quiesce = [generation] {
			GSDrainBackQueue();
			std::lock_guard lock(s_mutex);
			if (generation == s_composition.generation)
				s_composition.Quiesce(generation);
		};
		if (MTGS::IsOpen())
			MTGS::RunOnGSThread(std::move(quiesce));
		else
			quiesce();
	});
	return static_cast<jlong>(generation);
}

extern "C" JNIEXPORT jboolean JNICALL Java_com_armsx2_runtime_MetaStereoSupport_nativeQuiesced(JNIEnv*, jclass, jlong generation)
{
	std::lock_guard lock(s_mutex);
	return s_composition.generation == static_cast<uint64_t>(generation) && s_composition.quiesced;
}

extern "C" JNIEXPORT void JNICALL Java_com_armsx2_runtime_MetaStereoSupport_nativeCommitTransition(
	JNIEnv*, jclass, jlong generation, jboolean stereo)
{
	Host::RunOnCPUThread([generation, stereo] {
		auto commit = [generation, stereo, config = EmuConfig.GS] {
			GSDrainBackQueue();
			{
				std::lock_guard lock(s_mutex);
				if (!s_composition.Commit(static_cast<uint64_t>(generation), stereo))
					return;
			}
			Console.WriteLnFmt("Meta: committed {} surface (generation {}).", stereo ? "stereo" : "mono", generation);
			if (MTGS::IsOpen())
			{
				GSUpdateConfig(config);
				ImGuiManager::WindowResized();
			}
			std::lock_guard lock(s_mutex);
			if (s_composition.generation == static_cast<uint64_t>(generation))
				s_committed = static_cast<uint64_t>(generation);
		};
		if (MTGS::IsOpen())
		{
			MTGS::RunOnGSThread(std::move(commit));
			MTGS::PresentCurrentFrame();
		}
		else
			commit();
	});
}

extern "C" JNIEXPORT jboolean JNICALL Java_com_armsx2_runtime_MetaStereoSupport_nativeCommitted(JNIEnv*, jclass, jlong generation)
{
	std::lock_guard lock(s_mutex);
	return s_committed == static_cast<uint64_t>(generation) && s_composition.generation == s_committed && s_composition.CanPresent();
}

extern "C" JNIEXPORT void JNICALL Java_com_armsx2_runtime_MetaStereoSupport_nativeDestroySurface(JNIEnv*, jclass)
{
	{
		std::lock_guard lock(s_mutex);
		s_surface = false;
		UpdateDesired();
		s_composition.DestroySurface();
	}
	ScheduleSettings();
}

extern "C" JNIEXPORT jlong JNICALL Java_com_armsx2_runtime_MetaStereoSupport_nativeBufferSize(JNIEnv* env, jclass, jobject surface)
{
	ANativeWindow* window = ANativeWindow_fromSurface(env, surface);
	if (!window)
		return 0;
	const uint32_t width = ANativeWindow_getWidth(window);
	const uint32_t height = ANativeWindow_getHeight(window);
	ANativeWindow_release(window);
	return static_cast<jlong>((static_cast<uint64_t>(width) << 32) | height);
}
