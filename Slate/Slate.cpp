#include "Slate/Slate.hpp"

#include "Vulkan/Context.hpp"

#include <SDL3/SDL.h>

namespace Slate
{
	std::unique_ptr<Context> CreateContext(SDL_Window* window, const ContextConfig& config)
	{
		if (!window)
			return nullptr;

		if (!(SDL_GetWindowFlags(window) & SDL_WINDOW_VULKAN))
		{
			SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Slate: the window must be created with SDL_WINDOW_VULKAN");
			return nullptr;
		}

		auto context = std::make_unique<VulkanContext>(window, config);

		context->SelectPhysicalDevice();

		if (!context->FindGraphicsQueue())
			return nullptr;

		context->CreateDevice();

		context->InitializeVMA();

		context->CreateSwapChain();

		return context;
	}
}