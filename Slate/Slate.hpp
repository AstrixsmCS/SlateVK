#pragma once

#include <memory>
#include <string_view>
#include <filesystem>
#include <cstdint>

struct SDL_Window;

namespace Slate
{
	enum class VulkanVersion : uint8_t
	{
		Version_1_3 = 0,
		Version_1_4
	};

	struct ShaderModuleSpecification
	{
		std::string_view Source;
		std::filesystem::path FilePath{};
		const char* EntryPointName { "main" };
	};

	struct GraphicsPipelineSpecification final
	{
		uint32_t VertexShader { UINT32_MAX };
		uint32_t FragmentShader { UINT32_MAX };
	};

	struct ComputePipelineSpecification final
	{
		uint32_t ComputeShader { UINT32_MAX };
	};

	struct ContextConfig
	{
		VulkanVersion ApiVersion { VulkanVersion::Version_1_3 };

		bool EnableValidation { true };
		bool EnableGpuValidation { false };
		bool EnableSyncValidation { false };
	};

	class CommandBuffer
	{
	public:
		virtual ~CommandBuffer() = default;

		virtual void BeginRendering() = 0;
		virtual void EndRendering() = 0;

		virtual void BindGraphicsPipeline(uint32_t pipeline) = 0;
		virtual void BindComputePipeline(uint32_t pipeline) = 0;

		virtual void Draw(uint32_t vertexCount, uint32_t instanceCount = 1) = 0;
	};

	class Context
	{
	public:
		virtual ~Context() = default;

		virtual bool BeginFrame() = 0;
		virtual bool EndFrame() = 0;
		virtual CommandBuffer& GetCommandBuffer() = 0;

		virtual uint32_t CreateGraphicsPipeline(const GraphicsPipelineSpecification& spec) = 0;
		virtual uint32_t CreateComputePipeline(const ComputePipelineSpecification& spec) = 0;
		virtual uint32_t CreateShaderModule(const ShaderModuleSpecification& spec) = 0;
	};

	std::unique_ptr<Context> CreateContext(SDL_Window* window, const ContextConfig& config);
}