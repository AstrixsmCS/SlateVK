#pragma once

#include <memory>

struct SDL_Window;

namespace Slate
{
	enum class VulkanVersion : uint8_t
	{
		Version_1_3 = 0,
		Version_1_4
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
	};

	std::unique_ptr<Context> CreateContext(SDL_Window* window, const ContextConfig& config);
}