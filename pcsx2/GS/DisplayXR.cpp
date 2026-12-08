// Copyright (c) 2012- PPSSPP Project.

// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, version 2.0 or later versions.

// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License 2.0 for more details.

// A copy of the GPL 2.0 should have been included with the program.
// If not, see http://www.gnu.org/licenses/

// Official git repository and contact information can be found at
// https://github.com/hrydgard/ppsspp and http://www.ppsspp.org/.

#include "GS/DisplayXR.h"
#include "GS/DisplayXRPolicy.h"
#include "GS/Renderers/Vulkan/GSDeviceVK.h"
#include "GS/Renderers/Vulkan/GSTextureVK.h"
#include "VMManager.h"
#include "MTGS.h"
#include "Host.h"
#include "common/Console.h"
#include <algorithm>
#include <array>
#include <deque>
#include <utility>
#include <atomic>
#include <chrono>
#include <mutex>
#include <memory>
#include <map>
#include <optional>
#include <thread>
#include <condition_variable>
#include <pthread.h>
#include <jni.h>

namespace
{
	std::atomic<DisplayXRStatus> status{DisplayXRStatus::Unsupported};
	std::atomic<bool> eligible{false}, foreground{false}, camera{false}, active{false}, selected{false};
	std::atomic<bool> gameplay{false}, retryRequested{false}, hardwareRendering{false}, runtimeInstalled{false};
	std::atomic<uint64_t> generation{0};
	const char* const GENERIC_PROBLEM = "DisplayXR requires Vulkan hardware rendering with external-memory support.";
	std::atomic<const char*> renderProblem{GENERIC_PROBLEM};
	std::mutex environmentMutex;
	std::string reason;
	JavaVM* vm = nullptr;
	jweak owner = nullptr, activity = nullptr;
	using Geometry = DisplayXRPolicy::WindowGeometry;
	Geometry geometry;

	// Ported from PPSSPP 107f58c680: the OpenXR loader caches the thread's JNIEnv.
	// A native thread we attach must remain attached until it exits.
	class Env
	{
	public:
		Env()
		{
			if (vm && vm->GetEnv((void**)&env, JNI_VERSION_1_6) == JNI_EDETACHED)
			{
				thread_local Detach detach;
				if (vm->AttachCurrentThread(&env, nullptr) == JNI_OK)
					detach.vm = vm;
				else
					env = nullptr;
			}
		}
		JNIEnv* env = nullptr;

	private:
		struct Detach
		{
			JavaVM* vm = nullptr;
			~Detach()
			{
				if (vm)
					vm->DetachCurrentThread();
			}
		};
	};
	void JavaCall(const char* method)
	{
		Env e;
		if (!e.env)
			return;
		jobject ref;
		{
			std::lock_guard lock(environmentMutex);
			ref = e.env->NewLocalRef(owner);
		}
		if (!ref)
			return;
		jclass cls = e.env->GetObjectClass(ref);
		jmethodID id = e.env->GetMethodID(cls, method, "()V");
		if (id)
			e.env->CallVoidMethod(ref, id);
		if (e.env->ExceptionCheck())
		{
			e.env->ExceptionDescribe();
			e.env->ExceptionClear();
		}
		e.env->DeleteLocalRef(cls);
		e.env->DeleteLocalRef(ref);
	}
	void ScheduleSettings()
	{
		// Only the CPU thread may produce commands for MTGS. No settings file is changed.
		Host::RunOnCPUThread([] {
			if (VMManager::HasValidVM() && MTGS::IsOpen())
			{
				MTGS::ApplySettings();
				MTGS::PresentCurrentFrame();
			}
		});
	}
	void SetStatus(DisplayXRStatus value, const char* message)
	{
		bool changed;
		{
			std::lock_guard lock(environmentMutex);
			changed = status.load() != value;
			reason = message;
			status = value;
		}
		if (changed)
			ScheduleSettings();
	}
} // namespace
DisplayXRStatus DisplayXR_GetStatus() { return status.load(); }
bool DisplayXR_Eligible() { return eligible.load(); }
bool DisplayXR_RuntimeAvailable() { return status == DisplayXRStatus::Available; }
bool DisplayXR_Available() { return DisplayXRPolicy::RenderStereo(DisplayXR_RuntimeAvailable(), hardwareRendering && !renderProblem.load()); }
bool DisplayXR_Selected() { return selected.load(); }
bool DisplayXR_Active() { return active.load(); }
std::string DisplayXR_GetReason()
{
	if (DisplayXR_RuntimeAvailable())
	{
		if (!hardwareRendering && VMManager::HasValidVM())
			return "DisplayXR requires hardware rendering. Software rendering stays in 2D.";
		if (const char* problem = renderProblem.load())
			return problem;
		if (selected && !camera)
			return "DisplayXR needs camera permission for eye tracking. Select Retry to request it.";
	}
	std::lock_guard lock(environmentMutex);
	return reason;
}
void DisplayXR_SetSelected(bool value)
{
	if (selected.exchange(value) != value)
		JavaCall("refreshSurface");
}
void DisplayXR_SetHardwareRendering(bool hardware)
{
	if (hardwareRendering.exchange(hardware) != hardware && selected)
		ScheduleSettings();
}
void DisplayXR_SetRenderSupport(const char* problem)
{
	if (renderProblem.exchange(problem) != problem && selected)
		ScheduleSettings();
}
void DisplayXR_RequestRetry()
{
	retryRequested = true;
	JavaCall("retry");
}
void DisplayXR_Update()
{
	// GS thread only. Pausing and permissions affect presentation, never stereo allocation.
	static bool permissionRequested = false, failureShown = false, lastUsable = false;
	if (retryRequested.exchange(false))
		permissionRequested = false;
	const bool usable = selected && GSConfig.StereoDisplayXRReady && DisplayXR_Available();
	const bool running = VMManager::GetState() == VMState::Running && gameplay;
	const bool wants = usable && foreground && running;
	if (wants && !camera && !permissionRequested)
	{
		permissionRequested = true;
		JavaCall("requestCamera");
	}
	active = DisplayXRPolicy::Weave(usable, foreground, running, camera, true);
	if (usable != lastUsable)
	{
		lastUsable = usable;
		JavaCall("refreshSurface");
	}
	if (selected && status == DisplayXRStatus::Failed && !failureShown)
	{
		failureShown = true;
		Host::AddKeyedOSDMessage("DisplayXR", "DisplayXR output failed. Continuing in 2D; check DisplayXR setup.", 6.0f);
	}
	else if (status != DisplayXRStatus::Failed)
		failureShown = false;
	if (!selected || !foreground || !running)
		permissionRequested = false;
}
extern "C" JNIEXPORT void JNICALL Java_com_armsx2_runtime_DisplayXRSupport_nativeEnvironment(
	JNIEnv* env, jclass, jobject newOwner, jobject newActivity, jboolean supported, jboolean installed,
	jboolean resumed, jboolean permission, jboolean playing)
{
	if (!vm)
		env->GetJavaVM(&vm);
	{
		std::lock_guard lock(environmentMutex);
		if (owner)
			env->DeleteWeakGlobalRef(owner);
		if (activity)
			env->DeleteWeakGlobalRef(activity);
		owner = env->NewWeakGlobalRef(newOwner);
		activity = env->NewWeakGlobalRef(newActivity);
		generation++;
	}
	eligible = supported;
	runtimeInstalled = installed;
	foreground = resumed;
	camera = permission;
	gameplay = playing;
	if (!supported)
		SetStatus(DisplayXRStatus::Unsupported, "");
	else if (!installed)
		SetStatus(DisplayXRStatus::Missing, "Install DisplayXR to use glasses-free 3D on this device.");
	else if (status == DisplayXRStatus::Unsupported || status == DisplayXRStatus::Missing)
		SetStatus(DisplayXRStatus::Checking, "Checking DisplayXR compatibility.");
	if (!resumed || !playing)
	{
		active = false;
		retryRequested = true;
	}
	// A paused VM may not produce another frame. Stop its session on the GS thread.
	Host::RunOnCPUThread([] { if (selected && MTGS::IsOpen()) MTGS::PresentCurrentFrame(); });
}
extern "C" JNIEXPORT void JNICALL Java_com_armsx2_runtime_DisplayXRSupport_nativeEligible(JNIEnv*, jclass, jboolean value)
{
	eligible = value;
}
extern "C" JNIEXPORT void JNICALL Java_com_armsx2_runtime_DisplayXRSupport_nativeGeometry(
	JNIEnv*, jclass, jint x, jint y, jint width, jint height, jint display)
{
	std::lock_guard lock(environmentMutex);
	geometry = {x, y, width, height, display};
}
extern "C" JNIEXPORT jint JNICALL Java_com_armsx2_runtime_DisplayXRSupport_nativeStatus(JNIEnv*, jclass)
{
	return static_cast<jint>(DisplayXR_GetStatus());
}
extern "C" JNIEXPORT jstring JNICALL Java_com_armsx2_runtime_DisplayXRSupport_nativeReason(JNIEnv* env, jclass)
{
	return env->NewStringUTF(DisplayXR_GetReason().c_str());
}
extern "C" JNIEXPORT jboolean JNICALL Java_com_armsx2_runtime_DisplayXRSupport_nativeUsable(JNIEnv*, jclass)
{
	return DisplayXR_Selected() && DisplayXR_Available();
}
extern "C" JNIEXPORT void JNICALL Java_com_armsx2_runtime_DisplayXRSupport_nativeRetry(JNIEnv*, jclass) { DisplayXR_RequestRetry(); }

#include <android/hardware_buffer.h>
#include <dlfcn.h>
#include <unistd.h>
#include <poll.h>
#include <sys/system_properties.h>
#include <cstring>
#define XR_USE_PLATFORM_ANDROID
#define XR_USE_GRAPHICS_API_VULKAN
#define XR_NO_PROTOTYPES
#include "displayxr/openxr/openxr.h"
#include "displayxr/openxr/openxr_platform.h"
#include "displayxr/XR_DXR_weave.h"
#include "displayxr/XR_DXR_display_info.h"
#include "GS/DisplayXRSubmission.h"
namespace
{
	// The loader keeps the raw Context handle it's initialized with and uses it again on later calls
	// (runtime_interface.cpp asks the runtime broker through it), so it gets a global ref that's never deleted.
	// It also loads the runtime into our process, so it's never unloaded either.
	struct Loader
	{
		void* library = nullptr;
		PFN_xrGetInstanceProcAddr get = nullptr;
		jobject context = nullptr;

		bool Init(JNIEnv* env, jobject app)
		{
			if (get)
			{
				return true;
			}
			if (!library)
			{
				library = dlopen("libopenxr_loader.so", RTLD_NOW | RTLD_LOCAL);
			}
			if (!library)
			{
				return false;
			}
			auto proc = (PFN_xrGetInstanceProcAddr)dlsym(library, "xrGetInstanceProcAddr");
			PFN_xrInitializeLoaderKHR initialize = nullptr;
			if (!proc || XR_FAILED(proc(XR_NULL_HANDLE, "xrInitializeLoaderKHR", (PFN_xrVoidFunction*)&initialize)) || !initialize)
			{
				return false;
			}
			if (!context)
			{
				jclass cls = env->GetObjectClass(app);
				jmethodID getContext = env->GetMethodID(cls, "getApplicationContext", "()Landroid/content/Context;");
				jobject local = getContext ? env->CallObjectMethod(app, getContext) : nullptr;
				env->DeleteLocalRef(cls);
				if (env->ExceptionCheck())
				{
					env->ExceptionClear();
				}
				if (local)
				{
					context = env->NewGlobalRef(local);
					env->DeleteLocalRef(local);
				}
			}
			if (!context)
			{
				return false;
			}
			XrLoaderInitInfoAndroidKHR init{XR_TYPE_LOADER_INIT_INFO_ANDROID_KHR};
			init.applicationVM = vm;
			init.applicationContext = context;
			if (XR_FAILED(initialize((XrLoaderInitInfoBaseHeaderKHR*)&init)))
			{
				return false;
			}
			get = proc;
			return true;
		}
	} loader; // Guarded by xrMutex, like every XR.

	// Switches for testing on a device without a rebuild: adb shell setprop <name> 1 (0 to turn off).
	bool DebugProperty(const char* name)
	{
		char value[PROP_VALUE_MAX]{};
		return __system_property_get(name, value) > 0 && value[0] == '1';
	}
	// For switches that default to on: only an explicit 0 turns them off.
	bool DebugPropertyOff(const char* name)
	{
		char value[PROP_VALUE_MAX]{};
		return __system_property_get(name, value) > 0 && value[0] == '0';
	}

	bool Succeeded(XrResult result, const char* what)
	{
		if (XR_FAILED(result))
		{
			Console.Error("DisplayXR: %s failed: %d", what, (int)result);
			return false;
		}
		return true;
	}

	struct XR
	{
		PFN_xrGetInstanceProcAddr get = nullptr;
		PFN_xrCreateInstance create = nullptr;
		PFN_xrDestroyInstance destroy = nullptr;
		PFN_xrEnumerateInstanceExtensionProperties enumerate = nullptr;
		PFN_xrGetSystem getSystem = nullptr;
		PFN_xrCreateSession createSession = nullptr;
		PFN_xrDestroySession destroySession = nullptr;
		PFN_xrWeaveBindWindow2DXR bind = nullptr;
		PFN_xrWeaveSubmitDXR weave = nullptr;
		PFN_xrRequestDisplayModeDXR mode = nullptr;
		XrInstance instance = XR_NULL_HANDLE;
		XrSystemId system = XR_NULL_SYSTEM_ID;
		XrSession session = XR_NULL_HANDLE;
		bool presentFeedback = false; // v21: the runtime uses reported present times

		template <typename T>
		bool Load(const char* name, T& fn, XrInstance inst)
		{
			if (XR_SUCCEEDED(get(inst, name, (PFN_xrVoidFunction*)&fn)) && fn)
			{
				return true;
			}
			Console.Error("DisplayXR: %s is missing", name);
			return false;
		}
		bool Init(jobject app)
		{
			Env e;
			if (!e.env || !app)
			{
				return false;
			}
			if (!loader.Init(e.env, app))
			{
				Console.Error("DisplayXR: Couldn't initialize the OpenXR loader");
				return false;
			}
			get = loader.get;
			if (!Load("xrCreateInstance", create, XR_NULL_HANDLE) ||
				!Load("xrEnumerateInstanceExtensionProperties", enumerate, XR_NULL_HANDLE))
			{
				return false;
			}
			uint32_t count = 0;
			if (XR_FAILED(enumerate(nullptr, 0, &count, nullptr)))
			{
				return false;
			}
			std::vector<XrExtensionProperties> extensions(count, {XR_TYPE_EXTENSION_PROPERTIES});
			if (XR_FAILED(enumerate(nullptr, count, &count, extensions.data())))
			{
				return false;
			}
			auto has = [&](const char* name, uint32_t version) {
				for (const auto& ext : extensions)
				{
					if (!strcmp(ext.extensionName, name) && ext.extensionVersion >= version)
					{
						return true;
					}
				}
				return false;
			};
			if (!has(XR_DXR_WEAVE_EXTENSION_NAME, 20) || !has(XR_DXR_DISPLAY_INFO_EXTENSION_NAME, 22) ||
				!has(XR_KHR_VULKAN_ENABLE2_EXTENSION_NAME, 1))
			{
				Console.Error("DisplayXR: The runtime lacks an extension, or a new enough version of one");
				return false;
			}
			presentFeedback = has(XR_DXR_WEAVE_EXTENSION_NAME, 21);
			const char* names[] = {XR_KHR_ANDROID_CREATE_INSTANCE_EXTENSION_NAME, XR_KHR_VULKAN_ENABLE2_EXTENSION_NAME,
				XR_DXR_WEAVE_EXTENSION_NAME, XR_DXR_DISPLAY_INFO_EXTENSION_NAME};
			XrInstanceCreateInfoAndroidKHR android{XR_TYPE_INSTANCE_CREATE_INFO_ANDROID_KHR};
			android.applicationVM = vm;
			// Not the Activity: given one, the runtime's IPC client (Client.java, blockingConnect) adds an opaque
			// window of its own over the Activity's, for its compositor. We present the woven output ourselves,
			// so that window would only hide it, and one is added for every instance until the Activity is
			// destroyed. Its debug fd-handoff path passes a Service here, so a non-Activity Context is accepted.
			android.applicationActivity = loader.context;
			XrInstanceCreateInfo ci{XR_TYPE_INSTANCE_CREATE_INFO};
			ci.next = &android;
			strcpy(ci.applicationInfo.applicationName, "ARMCSX2-stereoscopic");
			ci.applicationInfo.apiVersion = XR_MAKE_VERSION(1, 1, 0);
			ci.enabledExtensionCount = 4;
			ci.enabledExtensionNames = names;
			if (!Succeeded(create(&ci, &instance), "xrCreateInstance"))
			{
				return false;
			}
			if (!Load("xrDestroyInstance", destroy, instance) || !Load("xrGetSystem", getSystem, instance) ||
				!Load("xrCreateSession", createSession, instance) || !Load("xrDestroySession", destroySession, instance) ||
				!Load("xrWeaveBindWindow2DXR", bind, instance) || !Load("xrWeaveSubmitDXR", weave, instance))
			{
				return false;
			}
			Load("xrRequestDisplayModeDXR", mode, instance);
			XrSystemGetInfo info{XR_TYPE_SYSTEM_GET_INFO};
			info.formFactor = XR_FORM_FACTOR_HEAD_MOUNTED_DISPLAY;
			if (XR_FAILED(getSystem(instance, &info, &system)))
			{
				info.formFactor = XR_FORM_FACTOR_HANDHELD_DISPLAY;
				if (!Succeeded(getSystem(instance, &info, &system), "xrGetSystem"))
				{
					return false;
				}
			}
			PFN_xrEnumerateDisplaysDXR displays = nullptr;
			if (!Load("xrEnumerateDisplaysDXR", displays, instance))
			{
				return false;
			}
			count = 0;
			if (!Succeeded(displays(instance, system, 0, &count, nullptr), "xrEnumerateDisplaysDXR"))
			{
				return false;
			}
			std::vector<XrDisplayDXR> panels(count, {XR_TYPE_DISPLAY_DXR});
			if (!Succeeded(displays(instance, system, count, &count, panels.data()), "xrEnumerateDisplaysDXR"))
			{
				return false;
			}
			for (const auto& panel : panels)
			{
				if (panel.vendorPluginId[0] && strcmp(panel.vendorPluginId, "sim-display") && strcmp(panel.vendorPluginId, "sim_display"))
				{
					return true;
				}
			}
			Console.Error("DisplayXR: No physical display among %d", (int)count);
			return false;
		}
		bool Session(GSDeviceVK* vk)
		{
			PFN_xrGetVulkanGraphicsRequirements2KHR requirements = nullptr;
			if (!Load("xrGetVulkanGraphicsRequirements2KHR", requirements, instance))
			{
				return false;
			}
			XrGraphicsRequirementsVulkanKHR req{XR_TYPE_GRAPHICS_REQUIREMENTS_VULKAN_KHR};
			if (!Succeeded(requirements(instance, system, &req), "xrGetVulkanGraphicsRequirements2KHR"))
			{
				return false;
			}
			PFN_xrGetVulkanGraphicsDevice2KHR graphicsDevice = nullptr;
			if (!Load("xrGetVulkanGraphicsDevice2KHR", graphicsDevice, instance))
			{
				return false;
			}
			XrVulkanGraphicsDeviceGetInfoKHR deviceInfo{XR_TYPE_VULKAN_GRAPHICS_DEVICE_GET_INFO_KHR};
			deviceInfo.systemId = system;
			deviceInfo.vulkanInstance = vk->GetVulkanInstance();
			VkPhysicalDevice physical = VK_NULL_HANDLE;
			if (!Succeeded(graphicsDevice(instance, &deviceInfo, &physical), "xrGetVulkanGraphicsDevice2KHR"))
			{
				return false;
			}
			if (physical != vk->GetPhysicalDevice())
			{
				Console.Error("DisplayXR: The runtime wants a different Vulkan physical device");
				return false;
			}
			XrGraphicsBindingVulkanKHR binding{XR_TYPE_GRAPHICS_BINDING_VULKAN_KHR};
			binding.instance = vk->GetVulkanInstance();
			binding.physicalDevice = vk->GetPhysicalDevice();
			binding.device = vk->GetDevice();
			binding.queueFamilyIndex = vk->GetGraphicsQueueFamilyIndex();
			XrSessionCreateInfo ci{XR_TYPE_SESSION_CREATE_INFO};
			ci.next = &binding;
			ci.systemId = system;
			if (!Succeeded(createSession(instance, &ci, &session), "xrCreateSession"))
			{
				return false;
			}
			Console.WriteLn("DisplayXR: Session created");
			return true;
		}
		~XR()
		{
			if (session)
			{
				if (mode)
				{
					mode(session, XR_DISPLAY_MODE_2D_DXR);
				}
				if (destroySession)
				{
					destroySession(session);
				}
			}
			if (instance && destroy)
			{
				destroy(instance);
			}
		}
	};
	std::mutex xrMutex;
	jobject Activity(JNIEnv* env)
	{
		std::lock_guard<std::mutex> lock(environmentMutex);
		return env->NewLocalRef(activity);
	}
} // namespace

extern "C" JNIEXPORT void JNICALL Java_com_armsx2_runtime_DisplayXRSupport_nativeProbe(JNIEnv* env, jclass, jobject app)
{
	uint64_t version;
	{
		std::lock_guard lock(environmentMutex);
		if (!runtimeInstalled || !env->IsSameObject(app, activity))
			return;
		version = generation;
	}
	bool ready = false;
	{
		std::lock_guard<std::mutex> lock(xrMutex);
		XR xr;
		ready = xr.Init(app);
	}
	bool changed = false;
	{
		std::lock_guard lock(environmentMutex);
		if (DisplayXRPolicy::CanApplyProbe(version, generation, foreground, eligible, runtimeInstalled))
		{
			reason = ready ? "DisplayXR runtime is available. Select DisplayXR to enable 3D." : "DisplayXR needs setup or an update. Open the installation guide.";
			const auto next = ready ? DisplayXRStatus::Available : DisplayXRStatus::NeedsSetup;
			changed = status.exchange(next) != next;
		}
	}
	if (changed)
		ScheduleSettings();
}

namespace
{
	struct AndroidBuffers
	{
		using Allocate = int (*)(const AHardwareBuffer_Desc*, AHardwareBuffer**);
		using Release = void (*)(AHardwareBuffer*);
		using Describe = void (*)(const AHardwareBuffer*, AHardwareBuffer_Desc*);
		Allocate allocate = nullptr;
		Release release = nullptr;
		Describe describe = nullptr;
		AndroidBuffers()
		{
			void* lib = dlopen("libandroid.so", RTLD_NOW | RTLD_LOCAL);
			if (lib)
			{
				allocate = (Allocate)dlsym(lib, "AHardwareBuffer_allocate");
				release = (Release)dlsym(lib, "AHardwareBuffer_release");
				describe = (Describe)dlsym(lib, "AHardwareBuffer_describe");
				dlclose(lib);
			}
		}
	} buffers;

	bool MemoryType(GSDeviceVK* vk, uint32_t bits, uint32_t* index)
	{
		VkPhysicalDeviceMemoryProperties properties{};
		vkGetPhysicalDeviceMemoryProperties(vk->GetPhysicalDevice(), &properties);
		for (uint32_t i = 0; i < properties.memoryTypeCount; i++)
		{
			if (bits & (1u << i))
			{
				*index = i;
				return true;
			}
		}
		return false;
	}
	struct SharedImage
	{
		GSDeviceVK* vk;
		AHardwareBuffer* buffer = nullptr;
		VkImage image = VK_NULL_HANDLE;
		VkDeviceMemory memory = VK_NULL_HANDLE;
		VkImageLayout layout = VK_IMAGE_LAYOUT_UNDEFINED;
		int width = 0, height = 0;
		bool valid = false;
		explicit SharedImage(GSDeviceVK* vk)
			: vk(vk)
		{
		}
		~SharedImage()
		{
			if (image)
			{
				vkDestroyImage(vk->GetDevice(), image, nullptr);
			}
			if (memory)
			{
				vkFreeMemory(vk->GetDevice(), memory, nullptr);
			}
			if (buffer && buffers.release)
			{
				buffers.release(buffer);
			}
		}
		bool Import(AHardwareBuffer* ahb)
		{
			buffer = ahb; // Takes the caller-owned AHardwareBuffer reference, including on failure.
			if (!buffers.describe || !buffers.release)
			{
				return false;
			}
			AHardwareBuffer_Desc desc{};
			buffers.describe(buffer, &desc);
			width = desc.width;
			height = desc.height;
			auto props = (PFN_vkGetAndroidHardwareBufferPropertiesANDROID)vkGetDeviceProcAddr(vk->GetDevice(), "vkGetAndroidHardwareBufferPropertiesANDROID");
			if (!props)
			{
				return false;
			}
			VkAndroidHardwareBufferFormatPropertiesANDROID format{VK_STRUCTURE_TYPE_ANDROID_HARDWARE_BUFFER_FORMAT_PROPERTIES_ANDROID};
			VkAndroidHardwareBufferPropertiesANDROID properties{VK_STRUCTURE_TYPE_ANDROID_HARDWARE_BUFFER_PROPERTIES_ANDROID};
			properties.pNext = &format;
			if (props(vk->GetDevice(), buffer, &properties) != VK_SUCCESS || format.format == VK_FORMAT_UNDEFINED)
			{
				return false;
			}
			VkExternalMemoryImageCreateInfo external{VK_STRUCTURE_TYPE_EXTERNAL_MEMORY_IMAGE_CREATE_INFO};
			external.handleTypes = VK_EXTERNAL_MEMORY_HANDLE_TYPE_ANDROID_HARDWARE_BUFFER_BIT_ANDROID;
			VkImageCreateInfo info{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
			info.pNext = &external;
			info.imageType = VK_IMAGE_TYPE_2D;
			info.format = format.format;
			info.extent = {desc.width, desc.height, 1};
			info.mipLevels = 1;
			info.arrayLayers = 1;
			info.samples = VK_SAMPLE_COUNT_1_BIT;
			info.tiling = VK_IMAGE_TILING_OPTIMAL;
			info.usage = VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
			if (vkCreateImage(vk->GetDevice(), &info, nullptr, &image) != VK_SUCCESS)
			{
				return false;
			}
			VkMemoryDedicatedAllocateInfo dedicated{VK_STRUCTURE_TYPE_MEMORY_DEDICATED_ALLOCATE_INFO};
			dedicated.image = image;
			VkImportAndroidHardwareBufferInfoANDROID import{VK_STRUCTURE_TYPE_IMPORT_ANDROID_HARDWARE_BUFFER_INFO_ANDROID};
			import.buffer = buffer;
			import.pNext = &dedicated;
			VkMemoryAllocateInfo alloc{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
			alloc.pNext = &import;
			alloc.allocationSize = properties.allocationSize;
			if (!MemoryType(vk, properties.memoryTypeBits, &alloc.memoryTypeIndex) ||
				vkAllocateMemory(vk->GetDevice(), &alloc, nullptr, &memory) != VK_SUCCESS ||
				vkBindImageMemory(vk->GetDevice(), image, memory, 0) != VK_SUCCESS)
			{
				return false;
			}
			valid = true;
			return true;
		}
		bool Create(int w, int h)
		{
			if (!buffers.allocate)
			{
				return false;
			}
			AHardwareBuffer_Desc desc{};
			desc.width = w;
			desc.height = h;
			desc.layers = 1;
			desc.format = AHARDWAREBUFFER_FORMAT_R8G8B8A8_UNORM;
			desc.usage = AHARDWAREBUFFER_USAGE_GPU_SAMPLED_IMAGE | AHARDWAREBUFFER_USAGE_GPU_COLOR_OUTPUT;
			AHardwareBuffer* ahb = nullptr;
			return buffers.allocate(&desc, &ahb) == 0 && Import(ahb);
		}
	};

	void Barrier(VkCommandBuffer cmd, VkImage image, VkImageLayout before, VkImageLayout after,
		uint32_t from = VK_QUEUE_FAMILY_IGNORED, uint32_t to = VK_QUEUE_FAMILY_IGNORED)
	{
		VkImageMemoryBarrier barrier{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
		barrier.oldLayout = before;
		barrier.newLayout = after;
		barrier.srcAccessMask = from == VK_QUEUE_FAMILY_FOREIGN_EXT ? 0 : VK_ACCESS_MEMORY_READ_BIT | VK_ACCESS_MEMORY_WRITE_BIT;
		barrier.dstAccessMask = to == VK_QUEUE_FAMILY_FOREIGN_EXT ? 0 : VK_ACCESS_MEMORY_READ_BIT | VK_ACCESS_MEMORY_WRITE_BIT;
		if (before == VK_IMAGE_LAYOUT_UNDEFINED)
		{
			barrier.srcAccessMask = 0;
		}
		barrier.srcQueueFamilyIndex = from;
		barrier.dstQueueFamilyIndex = to;
		barrier.image = image;
		barrier.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
		vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, 0,
			0, nullptr, 0, nullptr, 1, &barrier);
	}
	void Blit(VkCommandBuffer cmd, VkImage src, int sw, int sh, VkImage dst, int dw, int dh)
	{
		VkImageBlit blit{};
		blit.srcSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
		blit.dstSubresource = blit.srcSubresource;
		blit.srcOffsets[1] = {sw, sh, 1};
		blit.dstOffsets[1] = {dw, dh, 1};
		vkCmdBlitImage(cmd, src, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, dst, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &blit, VK_FILTER_NEAREST);
	}

	struct Capture
	{
		std::unique_ptr<GSTextureVK> atlas;
		Geometry geometry;
		uint64_t generation = 0;
		// Whether this frame's UI pass drew anything, and a hash of what it drew.
		bool overlay = true, overlay_known = false;
		uint64_t overlay_hash = 0;
	};
	class Renderer
	{
	public:
		explicit Renderer(GSDeviceVK* vk)
			: vk(vk)
		{
		}
		~Renderer()
		{
			Stop();
			for (auto& slot : slots)
			{
				if (slot.fence)
				{
					vkDestroyFence(vk->GetDevice(), slot.fence, nullptr);
				}
				if (slot.pool)
				{
					vkDestroyCommandPool(vk->GetDevice(), slot.pool, nullptr);
				}
				if (slot.ready)
				{
					vkDestroySemaphore(vk->GetDevice(), slot.ready, nullptr);
				}
				if (slot.done)
				{
					vkDestroySemaphore(vk->GetDevice(), slot.done, nullptr);
				}
			}
		}
		struct Slot
		{
			std::shared_ptr<Capture> capture;
			std::shared_ptr<SharedImage> input, overlay, output;
			VkCommandPool pool = VK_NULL_HANDLE;
			VkCommandBuffer cmd[2]{};
			VkFence fence = VK_NULL_HANDLE;
			VkSemaphore ready = VK_NULL_HANDLE, done = VK_NULL_HANDLE;
			bool submitted = false;
		} slots[GSDeviceVK::NUM_COMMAND_BUFFERS];
		GSDeviceVK* vk;
		std::unique_ptr<XR> xr;
		uint64_t sessionGeneration = 0;
		DisplayXRPolicy::WindowBinding windowBinding;
		// DisplayXR caches only the most recently imported input and overlay.
		// Keep their identities stable; slots retain old pairs across a resize.
		std::shared_ptr<SharedImage> input, overlay, output;
		DisplayXRPolicy::OverlayReuse overlayReuse;
		VkSemaphore inputsAvailable = VK_NULL_HANDLE;
		bool inputsPending = false;
		unsigned diagnostic_frames = 0, diagnostic_overlay_copies = 0, diagnostic_overlay_reuses = 0;
		double diagnostic_weave_ms = 0, diagnostic_submit_ms = 0;
		unsigned diagnostic_busy_waits = 0, diagnostic_unwoven = 0;
		double diagnostic_wait_ms = 0;

		// Pipelined weave (debug.armsx2.dxr.async, on unless set to 0; read when a session starts).
		// The GS thread records the copy of frame N into the shared input and hands the submit to a
		// worker thread, which makes the synchronous xrWeaveBindWindow2DXR/xrWeaveSubmitDXR calls and
		// imports a new woven output when there is one. The GS thread then presents the woven output
		// of frame N-1 in the same command buffer, so it only blocks on the cross-process call when
		// the weave of the previous frame is still running a whole frame later. Every queue submit
		// stays on the GS thread. One frame of added latency.
		struct WeaveJob
		{
			int width = 0, height = 0;
			Geometry geo;
			std::shared_ptr<SharedImage> input, overlay; // Alive until the weave returns.
			bool chainOverlay = false, overlayUnchanged = false, overlayKnown = false;
			uint64_t overlayHash = 0;
			int acquireFd = -1;
			XrWeaveSubmitPresentFeedbackDXR feedback{XR_TYPE_WEAVE_SUBMIT_PRESENT_FEEDBACK_DXR};
		};
		struct WeaveResult
		{
			bool ok = false;
			int width = 0, height = 0;         // The job's window size.
			uint32_t outWidth = 0, outHeight = 0; // What the DisplayXR runtime reported.
			uint64_t fenceValue = 0;
			int releaseFd = -1;                // Caller-owned. Waited before the shared input is written again.
			std::shared_ptr<SharedImage> output;
			bool chained = false;
			uint64_t overlayHash = 0;
			unsigned feedback = 0;
			double weaveMs = 0;
		};
		bool async = false;
		std::thread worker;
		std::mutex workerMutex;
		std::condition_variable workerWake;
		std::optional<WeaveJob> job;       // Guarded by workerMutex.
		std::optional<WeaveResult> result; // Guarded by workerMutex.
		bool workerQuit = false;           // Guarded by workerMutex.
		bool inFlight = false;             // GS thread: a job was handed and its result not collected yet.
		std::shared_ptr<SharedImage> workerOutput; // Worker thread only while a job is in flight.

		WeaveResult Weave(WeaveJob& j, bool diagnostics)
		{
			using Clock = std::chrono::steady_clock;
			const auto start = diagnostics ? Clock::now() : Clock::time_point{};
			WeaveResult r;
			r.width = j.width;
			r.height = j.height;
			r.chained = j.chainOverlay && j.overlayKnown;
			r.overlayHash = j.overlayHash;
			r.feedback = j.feedback.entryCount;
			DisplayXRSubmission submission(j.width, j.height, j.geo.x, j.geo.y, j.geo.display, j.input->buffer,
				j.chainOverlay ? j.overlay->buffer : nullptr, j.acquireFd, j.overlayUnchanged);
			XrWeaveOutputSyncDXR release{XR_TYPE_WEAVE_OUTPUT_SYNC_DXR};
			release.releaseFenceFd = -1;
			XrWeaveOutputDXR out{XR_TYPE_WEAVE_OUTPUT_DXR};
			out.next = &release;
			if (j.feedback.entryCount)
			{
				j.feedback.next = submission.info.next;
				submission.info.next = &j.feedback;
			}
			bool ok;
			{
				std::lock_guard<std::mutex> lock(xrMutex);
				ok = xr && windowBinding.Update(j.geo, [&] {
					return Succeeded(xr->bind(xr->session, &submission.bind), "xrWeaveBindWindow2DXR");
				}) &&
				     Succeeded(xr->weave(xr->session, &submission.info, &out), "xrWeaveSubmitDXR");
			}
			if (ok)
			{
				j.acquireFd = -1; // The service owns it after a successful submit.
				if (out.weavedTexture)
				{
					auto next = std::make_shared<SharedImage>(vk);
					ok = next->Import((AHardwareBuffer*)out.weavedTexture);
					next->layout = VK_IMAGE_LAYOUT_GENERAL;
					if (ok)
					{
						const bool changed = !workerOutput || workerOutput->width != next->width || workerOutput->height != next->height;
						workerOutput = std::move(next);
						if (changed)
							Console.WriteLn("DisplayXR: Woven output %dx%d", workerOutput->width, workerOutput->height);
					}
					else
					{
						Console.Error("DisplayXR: Couldn't import the woven output");
					}
				}
				if (ok && (!workerOutput || !DisplayXRPolicy::OutputMatches(j.width, j.height, out.width, out.height,
												workerOutput->width, workerOutput->height)))
				{
					Console.Error("DisplayXR: Woven output is %dx%d, the window %dx%d", (int)out.width, (int)out.height, j.width, j.height);
					ok = false;
				}
			}
			if (j.acquireFd >= 0)
				close(j.acquireFd);
			j.acquireFd = -1;
			r.ok = ok;
			r.outWidth = out.width;
			r.outHeight = out.height;
			r.fenceValue = out.fenceValue;
			r.releaseFd = release.releaseFenceFd;
			r.output = workerOutput;
			if (diagnostics)
				r.weaveMs = std::chrono::duration<double, std::milli>(Clock::now() - start).count();
			return r;
		}
		void WorkerMain()
		{
			Env e; // The OpenXR loader caches this thread's JNIEnv; stay attached until the thread exits.
			pthread_setname_np(pthread_self(), "DXR-weave"); // After attaching, which renames the thread.
			std::unique_lock<std::mutex> lock(workerMutex);
			for (;;)
			{
				workerWake.wait(lock, [&] { return workerQuit || job.has_value(); });
				if (!job)
					return; // A pending job is always finished first, so its acquire fd is never leaked.
				WeaveJob j = std::move(*job);
				job.reset();
				lock.unlock();
				WeaveResult r = Weave(j, DebugProperty("debug.armsx2.stereo.stats"));
				j = WeaveJob{}; // Drop the input references before reporting.
				lock.lock();
				result = std::move(r);
				workerWake.notify_all();
			}
		}
		// GS thread. Blocks until the weave in flight returns.
		std::optional<WeaveResult> Collect(double* waited_ms, bool* waited)
		{
			*waited = false;
			if (!inFlight)
				return std::nullopt;
			using Clock = std::chrono::steady_clock;
			std::unique_lock<std::mutex> lock(workerMutex);
			if (!result)
			{
				*waited = true;
				const auto start = Clock::now();
				workerWake.wait(lock, [&] { return result.has_value(); });
				*waited_ms += std::chrono::duration<double, std::milli>(Clock::now() - start).count();
			}
			std::optional<WeaveResult> r = std::move(result);
			result.reset();
			inFlight = false;
			return r;
		}
		void Hand(WeaveJob&& next)
		{
			{
				std::lock_guard<std::mutex> lock(workerMutex);
				job = std::move(next);
				workerQuit = false;
			}
			inFlight = true;
			if (!worker.joinable())
				worker = std::thread(&Renderer::WorkerMain, this);
			workerWake.notify_all();
		}
		// Lets the weave in flight return, then waits until the DisplayXR runtime is done with the
		// shared input and overlay, before anything they reference is released.
		void StopWorker()
		{
			if (worker.joinable())
			{
				{
					std::lock_guard<std::mutex> lock(workerMutex);
					workerQuit = true;
				}
				workerWake.notify_all();
				worker.join();
			}
			if (result && result->releaseFd >= 0)
			{
				pollfd fence{result->releaseFd, POLLIN, 0};
				poll(&fence, 1, 1000);
				close(result->releaseFd);
			}
			result.reset();
			job.reset();
			workerQuit = false;
			inFlight = false;
			workerOutput.reset();
		}

		// Present feedback (XR_DXR_weave v21). Each woven frame's swapchain present carries a
		// VK_GOOGLE_display_timing presentID; the platform's actualPresentTime for it (CLOCK_MONOTONIC
		// on Android) goes back to the runtime with that frame's fenceValue on a later submit. Raw
		// timestamps only: the runtime owns the prediction. Frames without a reported time are skipped.
		bool presentFeedback = false;
		bool wovenPending = false;
		uint64_t wovenFence = 0;
		uint32_t presentId = 0;
		struct PresentTag
		{
			uint32_t id = 0;
			uint64_t fence = 0;
		};
		std::array<PresentTag, 64> presentTags{};
		std::deque<XrWeavePresentFeedbackEntryDXR> presentTimes;
		PFN_vkGetPastPresentationTimingGOOGLE pastTiming = nullptr;
		unsigned diagnostic_feedback = 0;

		uint32_t PresentId()
		{
			if (!std::exchange(wovenPending, false))
				return 0;
			if (++presentId == 0)
				presentId = 1;
			presentTags[presentId % presentTags.size()] = {presentId, wovenFence};
			return presentId;
		}
		void CollectPresentTimes(VkSwapchainKHR swapchain)
		{
			if (!presentFeedback)
				return;
			if (!pastTiming)
				pastTiming = (PFN_vkGetPastPresentationTimingGOOGLE)vkGetDeviceProcAddr(vk->GetDevice(), "vkGetPastPresentationTimingGOOGLE");
			if (!pastTiming)
			{
				presentFeedback = false;
				return;
			}
			VkPastPresentationTimingGOOGLE timings[16];
			uint32_t count = static_cast<uint32_t>(std::size(timings));
			const VkResult res = pastTiming(vk->GetDevice(), swapchain, &count, timings);
			if (res != VK_SUCCESS && res != VK_INCOMPLETE)
				return;
			const bool trace = DebugProperty("debug.armsx2.dxr.pftrace");
			for (uint32_t i = 0; i < count; i++)
			{
				const auto& t = timings[i];
				auto& tag = presentTags[t.presentID % presentTags.size()];
				if (tag.id != t.presentID || t.presentID == 0 || t.actualPresentTime == 0)
					continue;
				presentTimes.push_back({tag.fence, static_cast<int64_t>(t.actualPresentTime)});
				if (trace)
					Console.WriteLn("DisplayXR: pftrace id=%u fence=%llu actual_ns=%llu earliest_ns=%llu margin_ns=%llu",
						t.presentID, (unsigned long long)tag.fence, (unsigned long long)t.actualPresentTime,
						(unsigned long long)t.earliestPresentTime, (unsigned long long)t.presentMargin);
				tag.id = 0;
			}
			while (presentTimes.size() > 16)
				presentTimes.pop_front();
		}

		bool WaitSlot(unsigned frame)
		{
			auto& slot = slots[frame];
			if (!slot.submitted)
				return true;
			if (vkWaitForFences(vk->GetDevice(), 1, &slot.fence, VK_TRUE, 1000000000ULL) != VK_SUCCESS)
				return false;
			slot.submitted = false;
			return true;
		}
		void Stop()
		{
			StopWorker();
			for (auto& slot : slots)
			{
				if (slot.submitted)
				{
					vkWaitForFences(vk->GetDevice(), 1, &slot.fence, VK_TRUE, UINT64_MAX);
					slot.submitted = false;
				}
				slot.input.reset();
				slot.overlay.reset();
				slot.output.reset();
				if (slot.ready)
				{
					vkDestroySemaphore(vk->GetDevice(), slot.ready, nullptr);
				}
				if (slot.done)
				{
					vkDestroySemaphore(vk->GetDevice(), slot.done, nullptr);
				}
				slot.ready = slot.done = VK_NULL_HANDLE;
			}
			if (xr)
			{
				std::lock_guard<std::mutex> lock(xrMutex);
				xr.reset();
			}
			windowBinding.Reset();
			overlayReuse.Reset();
			if (inputsAvailable)
				vkDestroySemaphore(vk->GetDevice(), inputsAvailable, nullptr);
			inputsAvailable = VK_NULL_HANDLE;
			inputsPending = false;
			input.reset();
			overlay.reset();
			output.reset();
			presentFeedback = wovenPending = false;
			presentTimes.clear();
			presentTags.fill({});
		}
		bool InitSlot(Slot& slot, int width, int height, bool reset_pool = true)
		{
			if (slot.submitted)
			{
				if (vkWaitForFences(vk->GetDevice(), 1, &slot.fence, VK_TRUE, 1000000000ULL) != VK_SUCCESS)
				{
					return false;
				}
				slot.submitted = false;
			}
			slot.output.reset();
			if (!slot.pool || !slot.fence || !slot.ready || !slot.done || !slot.cmd[0] || !slot.cmd[1])
			{
				if (slot.pool)
				{
					vkDestroyCommandPool(vk->GetDevice(), slot.pool, nullptr);
				}
				if (slot.fence)
				{
					vkDestroyFence(vk->GetDevice(), slot.fence, nullptr);
				}
				if (slot.ready)
				{
					vkDestroySemaphore(vk->GetDevice(), slot.ready, nullptr);
				}
				if (slot.done)
				{
					vkDestroySemaphore(vk->GetDevice(), slot.done, nullptr);
				}
				slot.pool = VK_NULL_HANDLE;
				slot.fence = VK_NULL_HANDLE;
				slot.ready = slot.done = VK_NULL_HANDLE;
				slot.cmd[0] = slot.cmd[1] = VK_NULL_HANDLE;
				VkCommandPoolCreateInfo pool{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};
				pool.queueFamilyIndex = vk->GetGraphicsQueueFamilyIndex();
				pool.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
				if (vkCreateCommandPool(vk->GetDevice(), &pool, nullptr, &slot.pool) != VK_SUCCESS)
				{
					return false;
				}
				VkCommandBufferAllocateInfo alloc{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
				alloc.commandPool = slot.pool;
				alloc.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
				alloc.commandBufferCount = 2;
				if (vkAllocateCommandBuffers(vk->GetDevice(), &alloc, slot.cmd) != VK_SUCCESS)
				{
					return false;
				}
				VkFenceCreateInfo fence{VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
				if (vkCreateFence(vk->GetDevice(), &fence, nullptr, &slot.fence) != VK_SUCCESS)
				{
					return false;
				}
				VkExportSemaphoreCreateInfo exportInfo{VK_STRUCTURE_TYPE_EXPORT_SEMAPHORE_CREATE_INFO};
				exportInfo.handleTypes = VK_EXTERNAL_SEMAPHORE_HANDLE_TYPE_SYNC_FD_BIT;
				VkSemaphoreCreateInfo sem{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
				sem.pNext = &exportInfo;
				if (vkCreateSemaphore(vk->GetDevice(), &sem, nullptr, &slot.ready) != VK_SUCCESS)
				{
					return false;
				}
				sem.pNext = nullptr;
				if (vkCreateSemaphore(vk->GetDevice(), &sem, nullptr, &slot.done) != VK_SUCCESS)
				{
					return false;
				}
			}
			if (!inputsAvailable)
			{
				VkSemaphoreCreateInfo sem{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
				if (vkCreateSemaphore(vk->GetDevice(), &sem, nullptr, &inputsAvailable) != VK_SUCCESS)
				{
					return false;
				}
			}
			if (!input || !input->valid || !overlay || !overlay->valid || input->width != width || input->height != height)
			{
				auto nextInput = std::make_shared<SharedImage>(vk);
				auto nextOverlay = std::make_shared<SharedImage>(vk);
				if (!nextInput->Create(width, height) || !nextOverlay->Create(width, height))
					return false;
				input = std::move(nextInput);
				overlay = std::move(nextOverlay);
				overlayReuse.Reset();
			}
			slot.input = input;
			slot.overlay = overlay;
			return !reset_pool || vkResetCommandPool(vk->GetDevice(), slot.pool, 0) == VK_SUCCESS;
		}
		bool Session()
		{
			if (xr && sessionGeneration != generation)
			{
				Stop();
			}
			if (xr)
			{
				return true;
			}
			Env e;
			if (!e.env)
			{
				return false;
			}
			const uint64_t version = generation;
			jobject app = Activity(e.env);
			std::lock_guard<std::mutex> lock(xrMutex);
			auto next = std::make_unique<XR>();
			bool ok = next->Init(app) && next->Session(vk);
			if (app)
			{
				e.env->DeleteLocalRef(app);
			}
			if (!ok || version != generation)
			{
				return false;
			}
			sessionGeneration = version;
			xr = std::move(next);
			presentFeedback = xr->presentFeedback && vk->GetOptionalExtensions().vk_google_display_timing;
			async = !DebugPropertyOff("debug.armsx2.dxr.async");
			Console.WriteLn("DisplayXR: weave %s", async ? "pipelined on a worker thread" : "synchronous on the GS thread");
			Console.WriteLn("DisplayXR: present feedback (v21) %s", presentFeedback ? "on, VK_GOOGLE_display_timing" :
				xr->presentFeedback ? "off: no VK_GOOGLE_display_timing" : "off: runtime older than weave v21");
			return true;
		}
		bool Present(int index, std::shared_ptr<Capture> capture, Geometry geo, VkImage backbuffer, VkSemaphore complete, bool allowWeave, bool& woven)
		{
			using Clock = std::chrono::steady_clock;
			const bool diagnostics = DebugProperty("debug.armsx2.stereo.stats");
			const auto submit_start = diagnostics ? Clock::now() : Clock::time_point{};
			woven = false;
			wovenPending = false;
			const int w = vk->GetWindowWidth(), h = vk->GetWindowHeight();
			if (geo.width != w || geo.height != h || w <= 0 || h <= 0)
			{
				Console.Error("DisplayXR: The window is %dx%d, the backbuffer %dx%d", geo.width, geo.height, w, h);
				return false;
			}
			const bool sessionReady = allowWeave && Session();
			auto& slot = slots[index];
			if (!InitSlot(slot, w, h))
			{
				return false;
			}
			slot.capture = std::move(capture);
			if (async)
				return PresentAsync(slot, w, h, geo, backbuffer, complete, sessionReady, diagnostics, submit_start, woven);
			auto* fb = slot.capture->atlas.get();
			// Empty UI: no overlay at all. Unchanged UI: the shared buffer already
			// holds it, so skip the copy and let the runtime reuse its filtered copy.
			const bool chainOverlay = slot.capture->overlay && !DebugProperty("debug.armsx2.dxr.nooverlay");
			const bool overlayUnchanged =
				chainOverlay && slot.capture->overlay_known && overlayReuse.Unchanged(slot.capture->overlay_hash);
			const bool copyOverlay = chainOverlay && !overlayUnchanged;
			SharedImage* const targets[] = {slot.input.get(), copyOverlay ? slot.overlay.get() : nullptr};
			const uint32_t family = vk->GetGraphicsQueueFamilyIndex();
			VkCommandBufferBeginInfo begin{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
			begin.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
			if (vkBeginCommandBuffer(slot.cmd[0], &begin) != VK_SUCCESS)
			{
				return false;
			}
			Barrier(slot.cmd[0], fb->GetImage(), fb->GetVkLayout(), VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
			Barrier(slot.cmd[0], backbuffer, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
			for (auto* target : targets)
			{
				if (!target)
					continue;
				Barrier(slot.cmd[0], target->image, target->layout, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
					target->layout == VK_IMAGE_LAYOUT_UNDEFINED ? VK_QUEUE_FAMILY_IGNORED : VK_QUEUE_FAMILY_FOREIGN_EXT,
					target->layout == VK_IMAGE_LAYOUT_UNDEFINED ? VK_QUEUE_FAMILY_IGNORED : family);
			}
			Blit(slot.cmd[0], fb->GetImage(), w, h, slot.input->image, w, h);
			if (copyOverlay)
				Blit(slot.cmd[0], backbuffer, w, h, slot.overlay->image, w, h);
			Barrier(slot.cmd[0], fb->GetImage(), VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, fb->GetVkLayout());
			Barrier(slot.cmd[0], backbuffer, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR);
			for (auto* target : targets)
			{
				if (!target)
					continue;
				Barrier(slot.cmd[0], target->image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_GENERAL, family, VK_QUEUE_FAMILY_FOREIGN_EXT);
				target->layout = VK_IMAGE_LAYOUT_GENERAL;
			}
			if (vkEndCommandBuffer(slot.cmd[0]) != VK_SUCCESS)
			{
				return false;
			}
			// The previous post-weave submit waits the runtime release fence before
			// signalling inputsAvailable. Wait it on the GPU before overwriting the
			// shared pair, including when we are presenting passthrough or fallback.
			const VkSemaphore inputWaits[] = {complete, inputsAvailable};
			const VkPipelineStageFlags stages[] = {VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT};
			VkSubmitInfo submit{VK_STRUCTURE_TYPE_SUBMIT_INFO};
			submit.waitSemaphoreCount = inputsPending ? 2 : 1;
			submit.pWaitSemaphores = inputWaits;
			submit.pWaitDstStageMask = stages;
			submit.commandBufferCount = 1;
			submit.pCommandBuffers = &slot.cmd[0];
			submit.signalSemaphoreCount = 1;
			submit.pSignalSemaphores = &slot.ready;
			if (vkQueueSubmit(vk->GetGraphicsQueue(), 1, &submit, VK_NULL_HANDLE) != VK_SUCCESS)
			{
				return false;
			}
			inputsPending = false;
			struct PresentSignal
			{
				VkQueue queue;
				VkSemaphore semaphore;
				Slot& slot;
				VkDevice device;
				bool pending = true;
				~PresentSignal()
				{
					if (pending)
					{
						VkSubmitInfo signal{VK_STRUCTURE_TYPE_SUBMIT_INFO};
						signal.signalSemaphoreCount = 1;
						signal.pSignalSemaphores = &semaphore;
						vkResetFences(device, 1, &slot.fence);
						slot.submitted = vkQueueSubmit(queue, 1, &signal, slot.fence) == VK_SUCCESS;
					}
				}
			} presentSignal{vk->GetGraphicsQueue(), complete, slot, vk->GetDevice()};
			// This fence also covers the previous output read, since both transfers use our graphics queue.
			auto exportFd = (PFN_vkGetSemaphoreFdKHR)vkGetDeviceProcAddr(vk->GetDevice(), "vkGetSemaphoreFdKHR");
			auto importFd = (PFN_vkImportSemaphoreFdKHR)vkGetDeviceProcAddr(vk->GetDevice(), "vkImportSemaphoreFdKHR");
			int fd = -1;
			VkSemaphoreGetFdInfoKHR fdInfo{VK_STRUCTURE_TYPE_SEMAPHORE_GET_FD_INFO_KHR};
			fdInfo.semaphore = slot.ready;
			fdInfo.handleType = VK_EXTERNAL_SEMAPHORE_HANDLE_TYPE_SYNC_FD_BIT;
			bool ok = sessionReady && exportFd && importFd && exportFd(vk->GetDevice(), &fdInfo, &fd) == VK_SUCCESS;
			DisplayXRSubmission submission(w, h, geo.x, geo.y, geo.display, slot.input->buffer,
				chainOverlay ? slot.overlay->buffer : nullptr, fd, overlayUnchanged);
			XrWeaveOutputSyncDXR release{XR_TYPE_WEAVE_OUTPUT_SYNC_DXR};
			release.releaseFenceFd = -1;
			XrWeaveOutputDXR out{XR_TYPE_WEAVE_OUTPUT_DXR};
			out.next = &release;
			XrWeaveSubmitPresentFeedbackDXR feedback{XR_TYPE_WEAVE_SUBMIT_PRESENT_FEEDBACK_DXR};
			while (feedback.entryCount < XR_WEAVE_PRESENT_FEEDBACK_MAX_ENTRIES_DXR && !presentTimes.empty())
			{
				feedback.entries[feedback.entryCount++] = presentTimes.front();
				presentTimes.pop_front();
			}
			if (feedback.entryCount)
			{
				feedback.next = submission.info.next;
				submission.info.next = &feedback;
			}
			const auto weave_start = diagnostics ? Clock::now() : Clock::time_point{};
			{
				std::lock_guard<std::mutex> lock(xrMutex);
				ok = ok && windowBinding.Update(geo, [&] {
					return Succeeded(xr->bind(xr->session, &submission.bind), "xrWeaveBindWindow2DXR");
				}) &&
				     Succeeded(xr->weave(xr->session, &submission.info, &out), "xrWeaveSubmitDXR");
			}
			overlayReuse.Submitted(ok, chainOverlay && slot.capture->overlay_known, slot.capture->overlay_hash);
			if (diagnostics)
				diagnostic_weave_ms += std::chrono::duration<double, std::milli>(Clock::now() - weave_start).count();
			if (ok)
			{
				fd = -1; // The service owns it after a successful submit.
				if (out.weavedTexture)
				{
					auto next = std::make_shared<SharedImage>(vk);
					ok = next->Import((AHardwareBuffer*)out.weavedTexture);
					next->layout = VK_IMAGE_LAYOUT_GENERAL;
					if (ok)
					{
						const bool changed = !output || output->width != next->width || output->height != next->height;
						output = std::move(next);
						if (changed)
							Console.WriteLn("DisplayXR: Woven output %dx%d", output->width, output->height);
					}
					else
					{
						Console.Error("DisplayXR: Couldn't import the woven output");
					}
				}
				if (ok && (!output || !DisplayXRPolicy::OutputMatches(w, h, out.width, out.height, output->width, output->height)))
				{
					Console.Error("DisplayXR: Woven output is %dx%d, the window %dx%d", (int)out.width, (int)out.height, w, h);
					ok = false;
				}
			}
			if (fd >= 0)
			{
				close(fd);
			}
			VkSemaphore wait = VK_NULL_HANDLE;
			if (release.releaseFenceFd >= 0)
			{
				VkImportSemaphoreFdInfoKHR imported{VK_STRUCTURE_TYPE_IMPORT_SEMAPHORE_FD_INFO_KHR};
				imported.semaphore = slot.done;
				imported.flags = VK_SEMAPHORE_IMPORT_TEMPORARY_BIT;
				imported.handleType = VK_EXTERNAL_SEMAPHORE_HANDLE_TYPE_SYNC_FD_BIT;
				imported.fd = release.releaseFenceFd;
				if (importFd && importFd(vk->GetDevice(), &imported) == VK_SUCCESS)
				{
					wait = slot.done;
				}
				else
				{
					pollfd fence{release.releaseFenceFd, POLLIN, 0};
					poll(&fence, 1, 1000);
					close(release.releaseFenceFd);
					ok = false;
				}
			}
			if (vkBeginCommandBuffer(slot.cmd[1], &begin) != VK_SUCCESS)
			{
				return false;
			}
			Barrier(slot.cmd[1], backbuffer, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
			if (ok && DebugProperty("debug.armsx2.dxr.passthrough"))
			{
				// What we hand the runtime, instead of what it weaves.
				Barrier(slot.cmd[1], fb->GetImage(), fb->GetVkLayout(), VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
				Blit(slot.cmd[1], fb->GetImage(), w, h, backbuffer, w, h);
				Barrier(slot.cmd[1], fb->GetImage(), VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, fb->GetVkLayout());
			}
			else if (ok)
			{
				wovenFence = out.fenceValue;
				wovenPending = presentFeedback;
				slot.output = output;
				Barrier(slot.cmd[1], output->image, VK_IMAGE_LAYOUT_GENERAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_QUEUE_FAMILY_FOREIGN_EXT, family);
				Blit(slot.cmd[1], output->image, w, h, backbuffer, w, h);
				Barrier(slot.cmd[1], output->image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_IMAGE_LAYOUT_GENERAL, family, VK_QUEUE_FAMILY_FOREIGN_EXT);
			}
			else
			{
				// Defined mono output on the failure frame; normal rendering resumes next frame.
				Barrier(slot.cmd[1], fb->GetImage(), fb->GetVkLayout(), VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
				Blit(slot.cmd[1], fb->GetImage(), w / 2, h, backbuffer, w, h);
				Barrier(slot.cmd[1], fb->GetImage(), VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, fb->GetVkLayout());
			}
			Barrier(slot.cmd[1], backbuffer, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR);
			if (vkEndCommandBuffer(slot.cmd[1]) != VK_SUCCESS)
			{
				return false;
			}
			submit.waitSemaphoreCount = wait ? 1 : 0;
			submit.pWaitSemaphores = &wait;
			submit.pCommandBuffers = &slot.cmd[1];
			const VkSemaphore outputSignals[] = {complete, inputsAvailable};
			submit.signalSemaphoreCount = 2;
			submit.pSignalSemaphores = outputSignals;
			vkResetFences(vk->GetDevice(), 1, &slot.fence);
			if (vkQueueSubmit(vk->GetGraphicsQueue(), 1, &submit, slot.fence) != VK_SUCCESS)
			{
				return false;
			}
			presentSignal.pending = false;
			slot.submitted = true;
			inputsPending = true;
			if (diagnostics)
			{
				diagnostic_submit_ms += std::chrono::duration<double, std::milli>(Clock::now() - submit_start).count();
				diagnostic_overlay_copies += copyOverlay;
				diagnostic_overlay_reuses += overlayUnchanged;
				diagnostic_feedback += feedback.entryCount;
				if (++diagnostic_frames == 60)
				{
					Console.WriteLn("DisplayXR: atlas=%dx%d half-SBS origin=%d,%d display=%d overlay_copies=%u "
						"overlay_reuses=%u submit_cpu_ms/frame=%.3f weave_cpu_ms/frame=%.3f present_feedback=%u",
						w, h, geo.x, geo.y, geo.display, diagnostic_overlay_copies, diagnostic_overlay_reuses,
						diagnostic_submit_ms / diagnostic_frames, diagnostic_weave_ms / diagnostic_frames, diagnostic_feedback);
					diagnostic_frames = diagnostic_overlay_copies = diagnostic_overlay_reuses = diagnostic_feedback = 0;
					diagnostic_submit_ms = diagnostic_weave_ms = 0;
				}
			}
			else
			{
				diagnostic_frames = diagnostic_overlay_copies = diagnostic_overlay_reuses = diagnostic_feedback = 0;
				diagnostic_submit_ms = diagnostic_weave_ms = 0;
			}
			woven = ok;
			return true;
		}
		// The pipelined present. One command buffer, recorded and submitted on the GS thread:
		//  1. collect the weave of the previous frame (blocks only if it is still running);
		//  2. wait its release fence: the DisplayXR runtime has finished reading the shared input
		//     and overlay, and has finished writing the woven output;
		//  3. copy this frame's atlas and UI into the shared input and overlay;
		//  4. blit the previous frame's woven output into the backbuffer;
		//  5. export the acquire fence (it covers both the writes of 3 and the read of 4, since the
		//     woven output is single-buffered) and hand this frame's submit to the worker.
		// The shared input and overlay keep their identities, so the DisplayXR runtime never has to
		// import them again. The first frame of a session has no woven output yet and shows the left
		// view instead.
		bool PresentAsync(Slot& slot, int w, int h, const Geometry& geo, VkImage backbuffer, VkSemaphore complete,
			bool sessionReady, bool diagnostics, std::chrono::steady_clock::time_point submit_start, bool& woven)
		{
			using Clock = std::chrono::steady_clock;
			bool waited = false;
			double waitMs = 0;
			std::optional<WeaveResult> r = Collect(&waitMs, &waited);
			bool failed = !sessionReady;
			if (r)
			{
				overlayReuse.Submitted(r->ok, r->chained, r->overlayHash);
				failed = failed || !r->ok;
			}
			auto exportFd = (PFN_vkGetSemaphoreFdKHR)vkGetDeviceProcAddr(vk->GetDevice(), "vkGetSemaphoreFdKHR");
			auto importFd = (PFN_vkImportSemaphoreFdKHR)vkGetDeviceProcAddr(vk->GetDevice(), "vkImportSemaphoreFdKHR");
			VkSemaphore release = VK_NULL_HANDLE;
			if (r && r->releaseFd >= 0)
			{
				VkImportSemaphoreFdInfoKHR imported{VK_STRUCTURE_TYPE_IMPORT_SEMAPHORE_FD_INFO_KHR};
				imported.semaphore = slot.done;
				imported.flags = VK_SEMAPHORE_IMPORT_TEMPORARY_BIT;
				imported.handleType = VK_EXTERNAL_SEMAPHORE_HANDLE_TYPE_SYNC_FD_BIT;
				imported.fd = r->releaseFd;
				if (importFd && importFd(vk->GetDevice(), &imported) == VK_SUCCESS)
				{
					release = slot.done;
				}
				else
				{
					pollfd fence{r->releaseFd, POLLIN, 0};
					poll(&fence, 1, 1000);
					close(r->releaseFd);
					failed = true;
				}
				r->releaseFd = -1;
			}
			const bool show = !failed && r && r->output &&
				DisplayXRPolicy::OutputMatches(w, h, r->outWidth, r->outHeight, r->output->width, r->output->height);
			const bool hand = !failed && exportFd && importFd;
			const bool passthrough = hand && DebugProperty("debug.armsx2.dxr.passthrough");
			auto* fb = slot.capture->atlas.get();
			const bool chainOverlay = hand && slot.capture->overlay && !DebugProperty("debug.armsx2.dxr.nooverlay");
			const bool overlayUnchanged =
				chainOverlay && slot.capture->overlay_known && overlayReuse.Unchanged(slot.capture->overlay_hash);
			const bool copyOverlay = chainOverlay && !overlayUnchanged;
			SharedImage* const targets[] = {hand ? slot.input.get() : nullptr, copyOverlay ? slot.overlay.get() : nullptr};
			const uint32_t family = vk->GetGraphicsQueueFamilyIndex();
			VkCommandBufferBeginInfo begin{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
			begin.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
			if (vkBeginCommandBuffer(slot.cmd[0], &begin) != VK_SUCCESS)
				return false;
			VkCommandBuffer cmd = slot.cmd[0];
			Barrier(cmd, fb->GetImage(), fb->GetVkLayout(), VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
			Barrier(cmd, backbuffer, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
			for (auto* target : targets)
			{
				if (!target)
					continue;
				Barrier(cmd, target->image, target->layout, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
					target->layout == VK_IMAGE_LAYOUT_UNDEFINED ? VK_QUEUE_FAMILY_IGNORED : VK_QUEUE_FAMILY_FOREIGN_EXT,
					target->layout == VK_IMAGE_LAYOUT_UNDEFINED ? VK_QUEUE_FAMILY_IGNORED : family);
			}
			if (hand)
				Blit(cmd, fb->GetImage(), w, h, slot.input->image, w, h);
			if (copyOverlay)
				Blit(cmd, backbuffer, w, h, slot.overlay->image, w, h);
			for (auto* target : targets)
			{
				if (!target)
					continue;
				Barrier(cmd, target->image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_GENERAL, family, VK_QUEUE_FAMILY_FOREIGN_EXT);
				target->layout = VK_IMAGE_LAYOUT_GENERAL;
			}
			// The UI has been read out of the backbuffer; now it receives the picture.
			Barrier(cmd, backbuffer, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
			if (passthrough)
			{
				Blit(cmd, fb->GetImage(), w, h, backbuffer, w, h);
			}
			else if (show)
			{
				Barrier(cmd, r->output->image, VK_IMAGE_LAYOUT_GENERAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_QUEUE_FAMILY_FOREIGN_EXT, family);
				Blit(cmd, r->output->image, w, h, backbuffer, w, h);
				Barrier(cmd, r->output->image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_IMAGE_LAYOUT_GENERAL, family, VK_QUEUE_FAMILY_FOREIGN_EXT);
			}
			else
			{
				// No woven frame yet (session start), or a failure: a defined mono picture.
				Blit(cmd, fb->GetImage(), w / 2, h, backbuffer, w, h);
			}
			Barrier(cmd, fb->GetImage(), VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, fb->GetVkLayout());
			Barrier(cmd, backbuffer, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR);
			if (vkEndCommandBuffer(cmd) != VK_SUCCESS)
				return false;
			// Submit 1 waits the frame's rendering and the previous release fence, and signals the
			// acquire fence for this frame's weave. Submit 2 re-signals the present semaphore and the
			// slot fence; kept separate so no binary semaphore is waited and signalled in one batch.
			const VkSemaphore waits[] = {complete, release};
			const VkPipelineStageFlags stages[] = {VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT};
			const VkSemaphore signals[] = {inputsAvailable, slot.ready};
			VkSubmitInfo submit{VK_STRUCTURE_TYPE_SUBMIT_INFO};
			submit.waitSemaphoreCount = release ? 2 : 1;
			submit.pWaitSemaphores = waits;
			submit.pWaitDstStageMask = stages;
			submit.commandBufferCount = 1;
			submit.pCommandBuffers = &cmd;
			submit.signalSemaphoreCount = hand ? 2 : 1;
			submit.pSignalSemaphores = signals;
			if (vkQueueSubmit(vk->GetGraphicsQueue(), 1, &submit, VK_NULL_HANDLE) != VK_SUCCESS)
				return false;
			VkSubmitInfo signal{VK_STRUCTURE_TYPE_SUBMIT_INFO};
			signal.waitSemaphoreCount = 1;
			signal.pWaitSemaphores = &inputsAvailable;
			signal.pWaitDstStageMask = stages;
			signal.signalSemaphoreCount = 1;
			signal.pSignalSemaphores = &complete;
			vkResetFences(vk->GetDevice(), 1, &slot.fence);
			if (vkQueueSubmit(vk->GetGraphicsQueue(), 1, &signal, slot.fence) != VK_SUCCESS)
				return false;
			slot.submitted = true;
			slot.output = show ? r->output : nullptr; // Kept until this slot's fence: the blit reads it.
			if (show && !passthrough)
			{
				wovenFence = r->fenceValue;
				wovenPending = presentFeedback;
			}
			unsigned feedbackCount = 0;
			if (hand)
			{
				int fd = -1;
				VkSemaphoreGetFdInfoKHR fdInfo{VK_STRUCTURE_TYPE_SEMAPHORE_GET_FD_INFO_KHR};
				fdInfo.semaphore = slot.ready;
				fdInfo.handleType = VK_EXTERNAL_SEMAPHORE_HANDLE_TYPE_SYNC_FD_BIT;
				if (exportFd(vk->GetDevice(), &fdInfo, &fd) != VK_SUCCESS)
				{
					failed = true;
				}
				else
				{
					WeaveJob j;
					j.width = w;
					j.height = h;
					j.geo = geo;
					j.input = slot.input;
					j.overlay = slot.overlay;
					j.chainOverlay = chainOverlay;
					j.overlayUnchanged = overlayUnchanged;
					j.overlayKnown = slot.capture->overlay_known;
					j.overlayHash = slot.capture->overlay_hash;
					j.acquireFd = fd;
					while (j.feedback.entryCount < XR_WEAVE_PRESENT_FEEDBACK_MAX_ENTRIES_DXR && !presentTimes.empty())
					{
						j.feedback.entries[j.feedback.entryCount++] = presentTimes.front();
						presentTimes.pop_front();
					}
					feedbackCount = j.feedback.entryCount;
					Hand(std::move(j));
				}
			}
			if (diagnostics)
			{
				diagnostic_submit_ms += std::chrono::duration<double, std::milli>(Clock::now() - submit_start).count();
				diagnostic_wait_ms += waitMs;
				diagnostic_busy_waits += waited;
				diagnostic_unwoven += !show;
				if (r)
					diagnostic_weave_ms += r->weaveMs;
				diagnostic_overlay_copies += copyOverlay;
				diagnostic_overlay_reuses += overlayUnchanged;
				diagnostic_feedback += feedbackCount;
				if (++diagnostic_frames == 60)
				{
					Console.WriteLn("DisplayXR: atlas=%dx%d half-SBS origin=%d,%d display=%d mode=async overlay_copies=%u "
						"overlay_reuses=%u submit_cpu_ms/frame=%.3f weave_cpu_ms/frame=%.3f gs_wait_ms/frame=%.3f "
						"busy_waits=%u unwoven=%u present_feedback=%u",
						w, h, geo.x, geo.y, geo.display, diagnostic_overlay_copies, diagnostic_overlay_reuses,
						diagnostic_submit_ms / diagnostic_frames, diagnostic_weave_ms / diagnostic_frames,
						diagnostic_wait_ms / diagnostic_frames, diagnostic_busy_waits, diagnostic_unwoven, diagnostic_feedback);
					diagnostic_frames = diagnostic_overlay_copies = diagnostic_overlay_reuses = diagnostic_feedback = 0;
					diagnostic_busy_waits = diagnostic_unwoven = 0;
					diagnostic_submit_ms = diagnostic_weave_ms = diagnostic_wait_ms = 0;
				}
			}
			else
			{
				diagnostic_frames = diagnostic_overlay_copies = diagnostic_overlay_reuses = diagnostic_feedback = 0;
				diagnostic_busy_waits = diagnostic_unwoven = 0;
				diagnostic_submit_ms = diagnostic_weave_ms = diagnostic_wait_ms = 0;
			}
			woven = !failed;
			return true;
		}
		std::shared_ptr<Capture> atlases[GSDeviceVK::NUM_COMMAND_BUFFERS];
	};

	std::map<GSDeviceVK*, std::unique_ptr<Renderer>> renderers; // GS thread only.
} // namespace
GSTextureVK* DisplayXR_Begin(GSDeviceVK* vk, unsigned frame, int width, int height)
{
	DisplayXR_Update();
	auto found = renderers.find(vk);
	if (!DisplayXR_Active() || !GSConfig.StereoDisplayXRReady)
	{
		if (found != renderers.end())
			found->second->Stop();
		return nullptr;
	}
	Geometry geo;
	{
		std::lock_guard lock(environmentMutex);
		geo = geometry;
	}
	if (!DisplayXRPolicy::MatchesSurface(geo.width, geo.height, width, height))
	{
		if (found != renderers.end())
			found->second->Stop();
		return nullptr;
	}
	auto& renderer = renderers[vk];
	if (!renderer)
		renderer = std::make_unique<Renderer>(vk);
	if (!renderer->WaitSlot(frame))
	{
		SetStatus(DisplayXRStatus::Failed, "DisplayXR frame timed out. Select Retry to reconnect.");
		return nullptr;
	}
	if (!renderer->Session())
	{
		SetStatus(DisplayXRStatus::Failed, "Couldn't create the DisplayXR session. Check runtime setup and the Vulkan driver.");
		return nullptr;
	}
	if (!renderer->InitSlot(renderer->slots[frame], width, height, false))
	{
		renderer->Stop();
		SetStatus(DisplayXRStatus::Failed, "Couldn't create DisplayXR shared buffers or sync fences.");
		return nullptr;
	}
	auto& capture = renderer->atlases[frame];
	if (!capture || capture->atlas->GetWidth() != width || capture->atlas->GetHeight() != height)
	{
		auto next = std::make_shared<Capture>();
		next->atlas = GSTextureVK::Create(GSTexture::RenderTarget, GSTexture::Format::Color, width, height, 1);
		if (!next->atlas)
		{
			renderer->Stop();
			SetStatus(DisplayXRStatus::Failed, "Couldn't allocate the DisplayXR stereo atlas.");
			return nullptr;
		}
		capture = std::move(next);
	}
	if (!capture->atlas->GetFramebuffer(false))
	{
		renderer->Stop();
		SetStatus(DisplayXRStatus::Failed, "Couldn't create the DisplayXR atlas framebuffer.");
		return nullptr;
	}
	capture->geometry = geo;
	capture->generation = generation.load();
	capture->overlay = true; // Until the UI pass reports otherwise: copy and chain it.
	capture->overlay_known = false;
	return capture->atlas.get();
}

void DisplayXR_SetOverlay(GSDeviceVK* vk, unsigned frame, bool drawn, uint64_t hash)
{
	const auto found = renderers.find(vk);
	if (found == renderers.end() || frame >= std::size(found->second->atlases) || !found->second->atlases[frame])
		return;
	auto& capture = *found->second->atlases[frame];
	capture.overlay = drawn;
	capture.overlay_known = true;
	capture.overlay_hash = hash;
}

void DisplayXR_DrawTestPattern(GSDeviceVK* vk, GSTextureVK* atlas)
{
	if (!DebugProperty("debug.armsx2.dxr.testpattern"))
		return;
	const int w = atlas->GetWidth(), h = atlas->GetHeight(), half = w / 2;
	// Distinct eye colors and displaced white bars isolate panel weaving from
	// game depth heuristics. No readback, shader compilation, or extra submit.
	for (unsigned eye = 0; eye < 2; eye++)
	{
		VkClearAttachment clear{};
		clear.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
		clear.clearValue.color.float32[eye ? 2 : 0] = 0.6f;
		clear.clearValue.color.float32[3] = 1;
		const int origin = eye ? half : 0, width = eye ? w - half : half;
		const VkClearRect rect{{{origin, 0}, {static_cast<unsigned>(width), static_cast<unsigned>(h)}}, 0, 1};
		vkCmdClearAttachments(vk->GetCurrentCommandBuffer(), 1, &clear, 1, &rect);
		clear.clearValue.color = {{1, 1, 1, 1}};
		const int marker_width = std::max(width / 32, 1);
		const int x = origin + std::clamp(width / 2 + (eye ? -width / 16 : width / 16), 0, width - marker_width);
		const VkClearRect marker{{{x, 0}, {static_cast<unsigned>(marker_width), static_cast<unsigned>(h)}}, 0, 1};
		vkCmdClearAttachments(vk->GetCurrentCommandBuffer(), 1, &clear, 1, &marker);
	}
}

bool DisplayXR_Present(GSDeviceVK* vk, unsigned frame, GSTextureVK* backbuffer, void* semaphore)
{
	auto found = renderers.find(vk);
	if (found == renderers.end())
		return false;
	auto& renderer = *found->second;
	const auto capture = renderer.atlases[frame];
	if (!capture)
		return false;
	const auto version = capture->generation;
	const bool allowWeave = foreground && active && version == generation;
	bool woven = false;
	const bool submitted = renderer.Present(frame, capture, capture->geometry, backbuffer->GetImage(), (VkSemaphore)semaphore, allowWeave, woven);
	// The failure path may leave an unexported, signalled binary semaphore, or a
	// runtime-owned buffer whose release fence could not be imported. Retire the
	// session after the fallback copy completes, before any retry can reuse them.
	if (submitted && !woven)
		renderer.Stop();
	if ((!submitted || !woven) && foreground && version == generation)
	{
		active = false;
		SetStatus(DisplayXRStatus::Failed, "DisplayXR output failed. Check runtime setup, permissions and native resolution.");
	}
	return submitted;
}
uint32_t DisplayXR_PresentId(GSDeviceVK* vk)
{
	const auto found = renderers.find(vk);
	return found != renderers.end() ? found->second->PresentId() : 0;
}
void DisplayXR_CollectPresentTimes(GSDeviceVK* vk, void* swapchain)
{
	const auto found = renderers.find(vk);
	if (found != renderers.end())
		found->second->CollectPresentTimes((VkSwapchainKHR)swapchain);
}
void DisplayXR_Stop(GSDeviceVK* vk)
{
	const auto found = renderers.find(vk);
	if (found != renderers.end())
		found->second->Stop();
	active = false;
}
void DisplayXR_Destroy(GSDeviceVK* vk)
{
	renderers.erase(vk);
	DisplayXR_SetRenderSupport(GENERIC_PROBLEM);
}
