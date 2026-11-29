#include "Context.hpp"

#include "Vulkan.hpp"

#define VOLK_IMPLEMENTATION
#include <volk.h>

#define VMA_IMPLEMENTATION
#include <vk_mem_alloc.h>

#include <SDL3/SDL_Vulkan.h>

namespace Slate
{
	VulkanContext::VulkanContext(SDL_Window* window)
		: m_Window(window)
	{
	}

	VulkanContext::~VulkanContext()
	{
	}
}