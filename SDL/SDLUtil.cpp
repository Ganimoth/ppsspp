#include <cstring>

#include <SDL3/SDL.h>

#include "ppsspp_config.h"

#if PPSSPP_PLATFORM(MAC) || PPSSPP_PLATFORM(IOS)
#include "SDL/SDLCocoaMetalLayer.h"
#endif

#include "Common/GPU/MiscTypes.h"
#include "Common/GPU/Vulkan/VulkanLoader.h"
#include "Common/GPU/Vulkan/VulkanContext.h"
#include "Common/GPU/GraphicsContext.h"

#include "SDL/SDLUtil.h"

// After VulkanLoader.h, or it declares its own Vulkan types.
#include <SDL3/SDL_vulkan.h>

#if PPSSPP_PLATFORM(LINUX)
#include <dlfcn.h>
#endif

using namespace PPSSPP_VK;

#if defined(VK_USE_PLATFORM_DISPLAY_KHR)
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#include <dirent.h>
#include <sys/ioctl.h>
#include <unistd.h>

// From drm.h, to not need libdrm.
#define DRM_SET_MASTER  _IO('d', 0x1e)
#define DRM_DROP_MASTER _IO('d', 0x1f)

static std::vector<int> g_sdlDrmFds;

static bool IsDrmCard(int fd) {
	char link[64], target[256];
	snprintf(link, sizeof(link), "/proc/self/fd/%d", fd);
	ssize_t len = readlink(link, target, sizeof(target) - 1);
	if (len <= 0) {
		return false;
	}
	target[len] = '\0';
	return !strncmp(target, "/dev/dri/card", 13);
}
#endif

void ReleaseDisplayToVulkan() {
#if defined(VK_USE_PLATFORM_DISPLAY_KHR)
	g_sdlDrmFds.clear();
	DIR *dir = opendir("/proc/self/fd");
	if (!dir) {
		return;
	}
	while (struct dirent *entry = readdir(dir)) {
		int fd = atoi(entry->d_name);
		if (fd > 2 && fd != dirfd(dir) && IsDrmCard(fd)) {
			// Fails if SDL has already dropped it, which is fine.
			ioctl(fd, DRM_DROP_MASTER, 0);
			g_sdlDrmFds.push_back(fd);
		}
	}
	closedir(dir);
#endif
}

void RestoreDisplayFromVulkan() {
#if defined(VK_USE_PLATFORM_DISPLAY_KHR)
	for (int fd : g_sdlDrmFds) {
		// SDL may have closed it, and the number may have been reused.
		if (IsDrmCard(fd) && ioctl(fd, DRM_SET_MASTER, 0) != 0) {
			WARN_LOG(Log::G3D, "Couldn't take DRM master back on fd %d", fd);
		}
	}
	g_sdlDrmFds.clear();
#endif
}

void PrepareSDLVulkanLoader() {
#if PPSSPP_PLATFORM(LINUX)
	std::string error;
	Dl_info info{};
	if (!VulkanLoad(&error) || !dladdr((void *)vkGetInstanceProcAddr, &info) || !info.dli_fname) {
		// Creating the window will fail, or SDL finds a loader on its own.
		return;
	}
	SDL_SetHint(SDL_HINT_VULKAN_LIBRARY, info.dli_fname);
	if (!SDL_Vulkan_LoadLibrary(info.dli_fname)) {
		WARN_LOG(Log::G3D, "SDL couldn't load the Vulkan loader '%s': %s", info.dli_fname, SDL_GetError());
	}
#endif
}

bool DetermineVulkanWindowSystem(SDL_Window *window, WindowDesc *desc, std::string *errorMessage) {
	_dbg_assert_(window);
	SDL_PropertiesID windowProps = SDL_GetWindowProperties(window);
	void *x11Display = SDL_GetPointerProperty(windowProps, SDL_PROP_WINDOW_X11_DISPLAY_POINTER, nullptr);
	if (x11Display != nullptr) {
		intptr_t x11Window = (intptr_t)SDL_GetNumberProperty(windowProps, SDL_PROP_WINDOW_X11_WINDOW_NUMBER, 0);
#if defined(VK_USE_PLATFORM_XLIB_KHR)
		desc->winsys = WINDOWSYSTEM_XLIB;
		desc->data1 = x11Display;
		desc->data2 = (void *)x11Window;
#elif defined(VK_USE_PLATFORM_XCB_KHR)
		desc->winsys = WINDOWSYSTEM_XCB;
		desc->data1 = (void *)XGetXCBConnection((Display *)x11Display);
		desc->data2 = (void *)x11Window;
#endif
		return true;
	}
#if defined(VK_USE_PLATFORM_WAYLAND_KHR)
	void *waylandDisplay = SDL_GetPointerProperty(windowProps, SDL_PROP_WINDOW_WAYLAND_DISPLAY_POINTER, nullptr);
	void *waylandSurface = SDL_GetPointerProperty(windowProps, SDL_PROP_WINDOW_WAYLAND_SURFACE_POINTER, nullptr);
	if (waylandDisplay != nullptr && waylandSurface != nullptr) {
		desc->winsys = WINDOWSYSTEM_WAYLAND;
		desc->data1 = waylandDisplay;
		desc->data2 = waylandSurface;
		return true;
	}
#elif defined(VK_USE_PLATFORM_METAL_EXT)
#if PPSSPP_PLATFORM(MAC)
	void *cocoaWindow = SDL_GetPointerProperty(windowProps, SDL_PROP_WINDOW_COCOA_WINDOW_POINTER, nullptr);
	if (cocoaWindow != nullptr) {
		desc->winsys = WINDOWSYSTEM_METAL_EXT;
		desc->data1 = makeWindowMetalCompatible(cocoaWindow);
		desc->data2 = nullptr;
		return true;
	}
#else
	// This path is currently not used as we do not use SDL on iOS, but it is here for completeness.
	void *uikitWindow = SDL_GetPointerProperty(windowProps, SDL_PROP_WINDOW_UIKIT_WINDOW_POINTER, nullptr);
	if (uikitWindow != nullptr) {
		desc->winsys = WINDOWSYSTEM_METAL_EXT;
		desc->data1 = makeWindowMetalCompatible(uikitWindow);
		desc->data2 = nullptr;
		return true;
	}
#endif
#endif  // VK_USE_PLATFORM_METAL_EXT
#if PPSSPP_PLATFORM(LINUX)
	// Other SDL video drivers. SDL's instance extensions tell what it presents to.
	Uint32 extensionCount = 0;
	const char * const *extensions = SDL_Vulkan_GetInstanceExtensions(&extensionCount);
	if (extensions) {
		desc->winsys = WINDOWSYSTEM_SDL;
		desc->data1 = window;
		desc->data2 = nullptr;
#if defined(VK_USE_PLATFORM_DISPLAY_KHR)
		for (Uint32 i = 0; i < extensionCount; i++) {
			if (!strcmp(extensions[i], VK_KHR_DISPLAY_EXTENSION_NAME)) {
				// Straight to the display. Ours handles panels mounted sideways, SDL's doesn't.
				desc->winsys = WINDOWSYSTEM_DISPLAY;
				desc->data1 = nullptr;
			}
		}
#endif
		return true;
	}
#endif
	if (errorMessage) {
		*errorMessage = "Unable to determine Vulkan window system from SDL3 window properties";
	}
	return false;
}
