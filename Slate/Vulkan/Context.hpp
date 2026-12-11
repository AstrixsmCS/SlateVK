#pragma once

#include "Slate/Slate.hpp"

#include <volk.h>
#include <vk_mem_alloc.h>

#include <slang-com-helper.h>
#include <slang-com-ptr.h>
#include <slang.h>

#include <vector>
#include <string_view>

namespace Slate
{
	struct DeviceQueues
	{
		uint32_t GraphicsQueueFamilyIndex { UINT32_MAX };

		VkQueue GraphicsQueue { VK_NULL_HANDLE };
	};

	struct ShaderModule final
	{
		VkShaderModuleCreateInfo CreateInfo
		{
			.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,
			.pNext = nullptr,
			.flags = 0,
			.codeSize = 0,
			.pCode = nullptr,
		};
	};

	struct GraphicsPipeline final
	{
		GraphicsPipelineSpecification Spec;

		VkShaderStageFlags ShaderStages { 0 };
		VkPipelineLayout PipelineLayout { VK_NULL_HANDLE };
		VkPipeline Pipeline { VK_NULL_HANDLE };
	};

	struct ComputePipeline final
	{
		ComputePipelineSpecification Spec;

		VkPipelineLayout PipelineLayout { VK_NULL_HANDLE };
		VkPipeline Pipeline { VK_NULL_HANDLE };
	};

	class ShaderCompiler final
	{
	public:
		ShaderCompiler() = default;

		bool Compile(std::string_view shaderSource, const char* entryPointName, std::vector<uint8_t>* outSPIRV);
	private:
		Slang::ComPtr<slang::IGlobalSession> m_GlobalSession;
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

		void CreateGraphicsPipeline(const GraphicsPipelineSpecification& spec) override;
		void CreateComputePipeline(const ComputePipelineSpecification& spec) override;
		uint32_t CreateShaderModule(const ShaderModuleSpecification& spec) override;
	private:
		void CreateInstance();
		void CreateSurface();

		ShaderModule CreateShaderModuleFromSPIRV(const void* spirv, size_t numBytes);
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

		ShaderCompiler m_ShaderCompiler;
		std::vector<ShaderModule> m_ShaderModules;
		std::vector<std::unique_ptr<uint32_t[]>> m_ShaderCode;

		std::vector<ComputePipeline> m_ComputePipelines;
		std::vector<GraphicsPipeline> m_GraphicsPipelines;
	};
}
