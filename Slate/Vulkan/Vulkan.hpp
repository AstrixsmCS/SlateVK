#pragma once

#include <volk.h>
#include <vulkan/vk_enum_string_helper.h>
#include <vulkan/utility/vk_struct_helper.hpp>

#include <cassert>
#include <cstdlib>
#include <print>
#include <source_location>
#include <string>

namespace Slate
{
	inline void CheckVkResult(VkResult result, std::source_location location = std::source_location::current())
	{
		if (result == VK_SUCCESS)
			return;

		std::println(stderr, "Vulkan error: {} ({}:{})", string_VkResult(result), location.file_name(), location.line());

		assert(false && "VK_CHECK failed");
		std::abort();
	}
}

#define VK_CHECK(expression) ::Slate::CheckVkResult((expression))

namespace Slate
{
	inline void SetDebugUtilsObjectName(VkDevice device, VkObjectType objectType, const std::string& name, const void* handle)
	{
		static_assert(sizeof(void*) == sizeof(uint64_t), "Vulkan handles require 64-bit pointers");

		if (!vkSetDebugUtilsObjectNameEXT)
			return;

		VkDebugUtilsObjectNameInfoEXT nameInfo = vku::InitStructHelper();
		nameInfo.objectType = objectType;
		nameInfo.objectHandle = reinterpret_cast<uint64_t>(handle);
		nameInfo.pObjectName = name.c_str();

		VK_CHECK(vkSetDebugUtilsObjectNameEXT(device, &nameInfo));
	}
}
