#pragma once

#include <SDL3/SDL.h>
#include "Common/GPU/MiscTypes.h"
#include <string>

struct WindowDesc;

// Loads the Vulkan loader ourselves first, then points SDL at the same one, so that both use one copy of it
// (opened with our flags, see VulkanLoader.cpp). Call before creating a Vulkan window.
void PrepareSDLVulkanLoader();

// With VK_KHR_display, the Vulkan driver sets the display mode itself, for which SDL's kmsdrm driver has to
// give up DRM master. Call Release after creating the window, before any Vulkan instance exists. Restore
// hands the display back to SDL, for falling back to OpenGL.
void ReleaseDisplayToVulkan();
void RestoreDisplayFromVulkan();

bool DetermineVulkanWindowSystem(SDL_Window *window, WindowDesc *desc, std::string *errorMessage);
