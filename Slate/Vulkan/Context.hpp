#pragma once

#include "Slate/Slate.hpp"

#include <volk.h>
#include <vk_mem_alloc.h>

#include <slang-com-helper.h>
#include <slang-com-ptr.h>
#include <slang.h>

#include <vector>
#include <string_view>
#include <filesystem>
#include <array>

namespace Slate
{
	class VulkanContext;

	struct DeviceQueues final
	{
		uint32_t GraphicsQueueFamilyIndex { UINT32_MAX };

		VkQueue GraphicsQueue { VK_NULL_HANDLE };
	};

	struct FrameData final
	{
		VkCommandPool CommandPool { VK_NULL_HANDLE };
		VkCommandBuffer CommandBuffer { VK_NULL_HANDLE };

		VkSemaphore AcquireSemaphore { VK_NULL_HANDLE };
	};

	class VulkanSwapChain final
	{
	public:
		VulkanSwapChain(VulkanContext& context, uint32_t width, uint32_t height);
		~VulkanSwapChain();

		VkResult AcquireNextImage(VkSemaphore acquireSemaphore);
		VkResult Present();

		VkImage GetCurrentImage() const { return m_Images[m_CurrentImageIndex]; }
		VkImageView GetCurrentImageView() const { return m_ImageViews[m_CurrentImageIndex]; }

		const VkSurfaceFormatKHR& GetSurfaceFormat() const { return m_SurfaceFormat; }
		uint32_t GetCurrentImageIndex() const { return m_CurrentImageIndex; }
		uint32_t GetImageCount() const { return static_cast<uint32_t>(m_Images.size()); }

		VkSemaphore GetPresentSemaphore() const { return m_PresentSemaphores[m_CurrentImageIndex]; }
	private:
		VkSurfaceFormatKHR ChooseSurfaceFormat() const;
		VkPresentModeKHR ChoosePresentMode() const;
	private:
		VulkanContext& m_Context;
		VkDevice m_Device { VK_NULL_HANDLE };
		VkQueue m_GraphicsQueue { VK_NULL_HANDLE };

		uint32_t m_Width { 0 };
		uint32_t m_Height { 0 };

		uint32_t m_CurrentImageIndex { 0 };

		VkSwapchainKHR m_SwapChain { VK_NULL_HANDLE };
		VkSurfaceFormatKHR m_SurfaceFormat { .format = VK_FORMAT_UNDEFINED };
		VkPresentModeKHR m_PresentMode { VK_PRESENT_MODE_FIFO_KHR };

		std::vector<VkImage> m_Images;
		std::vector<VkImageView> m_ImageViews;

		std::vector<VkSemaphore> m_PresentSemaphores;

		friend class VulkanCommandBuffer;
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
		bool Compile(const std::filesystem::path& shaderPath, const char* entryPointName, std::vector<uint8_t>* outSPIRV);
	private:
		Slang::ComPtr<slang::IGlobalSession> m_GlobalSession;
	};

	class VulkanCommandBuffer final : public CommandBuffer
	{
	public:
		VulkanCommandBuffer(VulkanContext& context);

		void BeginRendering() override;
		void EndRendering() override;

		void BindGraphicsPipeline(uint32_t pipeline) override;
		void BindComputePipeline(uint32_t pipeline) override;

		void Draw(uint32_t vertexCount, uint32_t instanceCount = 1) override;
	private:
		VulkanContext& m_Context;
		VkCommandBuffer m_CommandBuffer { VK_NULL_HANDLE };

		friend class VulkanContext;
	};

	class VulkanContext final : public Context
	{
	public:
		VulkanContext(SDL_Window* window, const ContextConfig& config);
		~VulkanContext() override;

		CommandBuffer& GetCommandBuffer() override { return m_ActiveCommandBuffer; }
		bool BeginFrame() override;
		bool EndFrame() override;

		void SelectPhysicalDevice();
		bool FindGraphicsQueue();
		void CreateDevice();
		void InitializeVMA();

		uint32_t CreateGraphicsPipeline(const GraphicsPipelineSpecification& spec) override;
		uint32_t CreateComputePipeline(const ComputePipelineSpecification& spec) override;
		uint32_t CreateShaderModule(const ShaderModuleSpecification& spec) override;

		bool CreateSwapChain();
	private:
		void CreateInstance();
		void CreateSurface();

		void CreateCommandBuffers();
		void CreateSyncResources();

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

		std::unique_ptr<VulkanSwapChain> m_SwapChain;

		VmaAllocator m_VmaAllocator { nullptr };

		ShaderCompiler m_ShaderCompiler;
		std::vector<ShaderModule> m_ShaderModules;
		std::vector<std::unique_ptr<uint32_t[]>> m_ShaderCode;

		std::vector<ComputePipeline> m_ComputePipelines;
		std::vector<GraphicsPipeline> m_GraphicsPipelines;

		// Frame resources
		static constexpr uint32_t MaxFramesInFlight = 3;

		std::array<FrameData, MaxFramesInFlight> m_FrameResources{};
		uint32_t m_FrameIndex { 0 };

		// Synchronization
		VkSemaphore m_TimelineSemaphore { VK_NULL_HANDLE };
		uint64_t m_NextSignalValue { MaxFramesInFlight + 1 };

		VulkanCommandBuffer m_ActiveCommandBuffer;

		bool m_SwapChainNeedsRecreation { false };

		friend class VulkanSwapChain;
		friend class VulkanCommandBuffer;
	};
}
