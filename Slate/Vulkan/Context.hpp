#pragma once

#include "Slate/Slate.hpp"

#include <volk.h>
#include <vk_mem_alloc.h>

namespace Slate
{

	class VulkanContext final : public Context
	{
	public:
		VulkanContext(SDL_Window* window);
		~VulkanContext() override;
	private:
		SDL_Window* m_Window = { nullptr };
	};
}
