#pragma once

#include <memory>
#include <string_view>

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
		const char* EntryPointName { "main" };
	};

	struct ContextConfig
	{
		VulkanVersion ApiVersion { VulkanVersion::Version_1_3 };

		bool EnableValidation { true };
		bool EnableGpuValidation { false };
		bool EnableSyncValidation { false };
	};

	class Context
	{
	public:
		virtual ~Context() = default;

		virtual void CreateShaderModule(const ShaderModuleSpecification& shaderModuleSpec) = 0;
	};

	std::unique_ptr<Context> CreateContext(SDL_Window* window, const ContextConfig& config);
}