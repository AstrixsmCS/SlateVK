#pragma once

#include "Slate/Slate.hpp"

#include <volk.h>
#include <vk_mem_alloc.h>

namespace Slate
{
	struct DeviceQueues
	{
		uint32_t GraphicsQueueFamilyIndex { UINT32_MAX };

		VkQueue GraphicsQueue { VK_NULL_HANDLE };
	};

	class VulkanContext final : public Context
	{
	public:
		VulkanContext(SDL_Window* window, const ContextConfig& config);
		~VulkanContext() override;

		void SelectPhysicalDevice();
		bool FindGraphicsQueue();
		void CreateDevice();
		void InitializeVMA();
	private:
		void CreateInstance();
		void CreateSurface();
	private:
		SDL_Window* m_Window { nullptr };
		ContextConfig m_Config{};

		VkInstance m_Instance { VK_NULL_HANDLE };
		VkDebugUtilsMessengerEXT m_DebugMessenger { VK_NULL_HANDLE };
		VkSurfaceKHR m_Surface { VK_NULL_HANDLE };

		VkPhysicalDevice m_PhysicalDevice { VK_NULL_HANDLE };
		VkDevice m_Device { VK_NULL_HANDLE };

		DeviceQueues m_DeviceQueues { .GraphicsQueueFamilyIndex = UINT32_MAX };

		VmaAllocator m_VmaAllocator { nullptr };
	};
}
