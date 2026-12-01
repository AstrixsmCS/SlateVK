#pragma once

#include "Slate/Slate.hpp"

#include <volk.h>
#include <vk_mem_alloc.h>

namespace Slate
{
	struct DeviceQueues
	{
		static constexpr uint32_t InvalidIndex = UINT32_MAX;

		uint32_t GraphicsQueueFamilyIndex { InvalidIndex };

		VkQueue GraphicsQueue { VK_NULL_HANDLE };
	};

	class VulkanContext final : public Context
	{
	public:
		VulkanContext(SDL_Window* window, const ContextConfig& config);
		~VulkanContext() override;

		void SelectPhysicalDevice();
		bool FindGraphicsQueue();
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
		// VkDevice m_Device { VK_NULL_HANDLE };

		DeviceQueues m_DeviceQueues { DeviceQueues::InvalidIndex };
	};
}
