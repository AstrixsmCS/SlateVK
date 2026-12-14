#include "Context.hpp"

#include "Vulkan.hpp"

#define VOLK_IMPLEMENTATION
#include <volk.h>

#define VMA_IMPLEMENTATION
#include <vk_mem_alloc.h>

#include <SDL3/SDL_Vulkan.h>

#include <vector>
#include <fstream>
#include <iterator>
#include <string>
#include <algorithm>

namespace Slate
{
	static VKAPI_ATTR VkBool32 VKAPI_CALL DebugCallback(
		VkDebugUtilsMessageSeverityFlagBitsEXT messageSeverity,
		[[maybe_unused]] VkDebugUtilsMessageTypeFlagsEXT messageTypes,
		const VkDebugUtilsMessengerCallbackDataEXT* pCallbackData,
		[[maybe_unused]] void* pUserData)
	{
		if (messageSeverity >= VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT)
		{
			std::println("Validation Layer: {}", pCallbackData->pMessage);
		}

		return VK_FALSE;
	}

	VulkanContext::VulkanContext(SDL_Window* window, const ContextConfig& config)
		: m_Window(window), m_Config(config)
	{
		if (!m_Window)
			return;

		auto getInstanceProc = reinterpret_cast<PFN_vkGetInstanceProcAddr>(SDL_Vulkan_GetVkGetInstanceProcAddr());

		if (!getInstanceProc)
		{
			std::println(stderr, "Failed to retrieve Vulkan loader: {}", SDL_GetError());
			return;
		}

		volkInitializeCustom(getInstanceProc);

		CreateInstance();
		CreateSurface();
	}

	VulkanContext::~VulkanContext()
	{
		if (m_Device != VK_NULL_HANDLE)
		{
			vkDeviceWaitIdle(m_Device);

			if (m_TimelineSemaphore != VK_NULL_HANDLE)
				vkDestroySemaphore(m_Device, m_TimelineSemaphore, nullptr);

			for (const FrameData& frame : m_FrameResources)
			{
				if (frame.AcquireSemaphore != VK_NULL_HANDLE)
					vkDestroySemaphore(m_Device, frame.AcquireSemaphore, nullptr);

				if (frame.CommandPool != VK_NULL_HANDLE)
					vkDestroyCommandPool(m_Device, frame.CommandPool, nullptr); // Destroys buffers implicitly
			}

			m_SwapChain.reset();

			for (const GraphicsPipeline& pipeline : m_GraphicsPipelines)
			{
				if (pipeline.Pipeline != VK_NULL_HANDLE)
					vkDestroyPipeline(m_Device, pipeline.Pipeline, nullptr);

				if (pipeline.PipelineLayout != VK_NULL_HANDLE)
					vkDestroyPipelineLayout(m_Device, pipeline.PipelineLayout, nullptr);
			}

			for (const ComputePipeline& pipeline : m_ComputePipelines)
			{
				if (pipeline.Pipeline != VK_NULL_HANDLE)
					vkDestroyPipeline(m_Device, pipeline.Pipeline, nullptr);

				if (pipeline.PipelineLayout != VK_NULL_HANDLE)
					vkDestroyPipelineLayout(m_Device, pipeline.PipelineLayout, nullptr);
			}

			if (m_VmaAllocator != nullptr)
				vmaDestroyAllocator(m_VmaAllocator);

			vkDestroyDevice(m_Device, nullptr);
		}

		if (m_Surface != VK_NULL_HANDLE)
			SDL_Vulkan_DestroySurface(m_Instance, m_Surface, nullptr);

		if (m_DebugMessenger != VK_NULL_HANDLE)
			vkDestroyDebugUtilsMessengerEXT(m_Instance, m_DebugMessenger, nullptr);

		if (m_Instance != VK_NULL_HANDLE)
			vkDestroyInstance(m_Instance, nullptr);

		volkFinalize();
	}

	void VulkanContext::CreateInstance()
	{
		uint32_t sdlExtensionCount = 0;
		const char* const* sdlExtensions = SDL_Vulkan_GetInstanceExtensions(&sdlExtensionCount);

		if (!sdlExtensions)
		{
			std::println(stderr, "Failed to retrieve Vulkan extensions: {}", SDL_GetError());
			return;
		}

		std::vector<const char*> requestedExtensions(sdlExtensions, sdlExtensions + sdlExtensionCount);
		std::vector<const char*> requestedLayers;

		if (m_Config.EnableValidation)
		{
			requestedExtensions.push_back(VK_EXT_DEBUG_UTILS_EXTENSION_NAME);
			requestedExtensions.push_back(VK_EXT_LAYER_SETTINGS_EXTENSION_NAME);
			requestedLayers.push_back("VK_LAYER_KHRONOS_validation");
		}

		const VkApplicationInfo appInfo
		{
			.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO,
			.pApplicationName = "Slate",
			.pEngineName = "Slate",
			.apiVersion = m_Config.ApiVersion == VulkanVersion::Version_1_4 ? VK_API_VERSION_1_4 : VK_API_VERSION_1_3
		};

		const VkBool32 gpuEnableValidation = m_Config.EnableGpuValidation ? VK_TRUE : VK_FALSE;
		const VkBool32 syncEnableValidation = m_Config.EnableSyncValidation ? VK_TRUE : VK_FALSE;

		const VkLayerSettingEXT settings[]
		{
			{
				.pLayerName = "VK_LAYER_KHRONOS_validation",
				.pSettingName = "gpuav_enable",
				.type = VK_LAYER_SETTING_TYPE_BOOL32_EXT,
				.valueCount = 1,
				.pValues = &gpuEnableValidation
			},
			{
				.pLayerName = "VK_LAYER_KHRONOS_validation",
				.pSettingName = "validate_sync",
				.type = VK_LAYER_SETTING_TYPE_BOOL32_EXT,
				.valueCount = 1,
				.pValues = &syncEnableValidation
			}
		};

		const VkLayerSettingsCreateInfoEXT settingsInfo
		{
			.sType = VK_STRUCTURE_TYPE_LAYER_SETTINGS_CREATE_INFO_EXT,
			.settingCount = static_cast<uint32_t>(std::size(settings)),
			.pSettings = settings
		};

		const VkInstanceCreateInfo instanceInfo
		{
			.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,
			.pNext = m_Config.EnableValidation ? &settingsInfo : nullptr,
			.pApplicationInfo = &appInfo,
			.enabledLayerCount = static_cast<uint32_t>(requestedLayers.size()),
			.ppEnabledLayerNames = requestedLayers.data(),
			.enabledExtensionCount = static_cast<uint32_t>(requestedExtensions.size()),
			.ppEnabledExtensionNames = requestedExtensions.data(),
		};

		VK_CHECK(vkCreateInstance(&instanceInfo, nullptr, &m_Instance));

		volkLoadInstance(m_Instance);

		if (m_Config.EnableValidation)
		{
			const VkDebugUtilsMessengerCreateInfoEXT debugInfo
			{
				.sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT,
				.messageSeverity = VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT,
				.messageType = VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT,
				.pfnUserCallback = &DebugCallback
			};

			VK_CHECK(vkCreateDebugUtilsMessengerEXT(m_Instance, &debugInfo, nullptr, &m_DebugMessenger));
		}
	}

	void VulkanContext::CreateSurface()
	{
		if (!SDL_Vulkan_CreateSurface(m_Window, m_Instance, nullptr, &m_Surface))
		{
			std::println(stderr, "Failed to create Vulkan surface: {}", SDL_GetError());
		}
	}

	void VulkanContext::SelectPhysicalDevice()
	{
		uint32_t deviceCount = 0;
		VK_CHECK(vkEnumeratePhysicalDevices(m_Instance, &deviceCount, nullptr));
		std::vector<VkPhysicalDevice> devices(deviceCount);
		VK_CHECK(vkEnumeratePhysicalDevices(m_Instance, &deviceCount, devices.data()));

		VkPhysicalDevice selectedDevice = VK_NULL_HANDLE;
		if (deviceCount)
		{
			selectedDevice = devices[0];

			for (auto &device : devices)
			{
				VkPhysicalDeviceProperties properties{};
				vkGetPhysicalDeviceProperties(device, &properties);
				if (properties.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU)
				{
					selectedDevice = device;
					break;
				}
			}
		}

		m_PhysicalDevice = selectedDevice;
	}

	bool VulkanContext::FindGraphicsQueue()
	{
		uint32_t queueFamilyCount = 0;
		vkGetPhysicalDeviceQueueFamilyProperties2(m_PhysicalDevice, &queueFamilyCount, nullptr);
		std::vector<VkQueueFamilyProperties2> queueFamilies(queueFamilyCount, { .sType = VK_STRUCTURE_TYPE_QUEUE_FAMILY_PROPERTIES_2 });
		vkGetPhysicalDeviceQueueFamilyProperties2(m_PhysicalDevice, &queueFamilyCount, queueFamilies.data());

		for (uint32_t familyIndex = 0; familyIndex < queueFamilyCount; familyIndex++)
		{
			const auto &properties = queueFamilies[familyIndex];

			const bool supportsPresent = SDL_Vulkan_GetPresentationSupport(m_Instance, m_PhysicalDevice, familyIndex);

			if ((properties.queueFamilyProperties.queueFlags & VK_QUEUE_GRAPHICS_BIT) && supportsPresent)
			{
				m_DeviceQueues.GraphicsQueueFamilyIndex = familyIndex;
				return true;
			}
		}

		return false;
	}

	void VulkanContext::CreateDevice()
	{
		VkPhysicalDeviceVulkan14Features supportedFeatures14
		{ .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_4_FEATURES, .pNext = nullptr };
		VkPhysicalDeviceVulkan13Features supportedFeatures13
		{ .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES, .pNext = m_Config.ApiVersion == VulkanVersion::Version_1_4 ? &supportedFeatures14 : nullptr };
		VkPhysicalDeviceVulkan12Features supportedFeatures12
		{ .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES, .pNext = &supportedFeatures13 };
		VkPhysicalDeviceVulkan11Features supportedFeatures11
		{ .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_1_FEATURES, .pNext = &supportedFeatures12 };
		VkPhysicalDeviceFeatures2 supportedFeatures
		{ .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2, .pNext = &supportedFeatures11 };
		vkGetPhysicalDeviceFeatures2(m_PhysicalDevice, &supportedFeatures);

		if (!supportedFeatures13.synchronization2 ||
			!supportedFeatures13.dynamicRendering ||
			!supportedFeatures12.timelineSemaphore ||
			!supportedFeatures11.shaderDrawParameters ||
			(m_Config.ApiVersion == VulkanVersion::Version_1_4 &&
				!supportedFeatures14.maintenance5))
		{
			std::println(stderr, "Physical device doesn't meet feature requirements!");
			return;
		}

		VkPhysicalDeviceVulkan14Features features14
		{
			.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_4_FEATURES,
			.pNext = nullptr,
			.maintenance5 = VK_TRUE,
		};
		VkPhysicalDeviceVulkan13Features features13
		{
			.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES,
			.pNext = m_Config.ApiVersion == VulkanVersion::Version_1_4 ? &features14 : nullptr,
			.synchronization2 = VK_TRUE,
			.dynamicRendering = VK_TRUE
		};
		VkPhysicalDeviceVulkan12Features features12
		{
			.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES,
			.pNext = &features13,
			.timelineSemaphore = VK_TRUE
		};
		VkPhysicalDeviceVulkan11Features features11
		{
			.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_1_FEATURES,
			.pNext = &features12,
			.shaderDrawParameters = VK_TRUE,
		};
		VkPhysicalDeviceFeatures2 features
		{
			.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2,
			.pNext = &features11,
		};

		const float queuePriority = 1.0f;
		VkDeviceQueueCreateInfo graphicsQueueInfo
		{
			.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,
			.queueFamilyIndex = m_DeviceQueues.GraphicsQueueFamilyIndex,
			.queueCount = 1,
			.pQueuePriorities = &queuePriority
		};

		const std::vector<const char*> deviceExtensions { VK_KHR_SWAPCHAIN_EXTENSION_NAME };

		VkDeviceCreateInfo deviceInfo
		{
			.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,
			.pNext = &features,
			.queueCreateInfoCount = 1,
			.pQueueCreateInfos = &graphicsQueueInfo,
			.enabledExtensionCount = static_cast<uint32_t>(deviceExtensions.size()),
			.ppEnabledExtensionNames = deviceExtensions.data(),
			.pEnabledFeatures = nullptr // feature struct chain is in pNext
		};

		VK_CHECK(vkCreateDevice(m_PhysicalDevice, &deviceInfo, nullptr, &m_Device));

		volkLoadDevice(m_Device);

		vkGetDeviceQueue(m_Device, m_DeviceQueues.GraphicsQueueFamilyIndex, 0, &m_DeviceQueues.GraphicsQueue);
		if (!m_DeviceQueues.GraphicsQueue)
		{
			std::println("Couldn't get the graphics queue!");
		}

		CreateSyncResources();
		CreateCommandBuffers();
	}

	void VulkanContext::InitializeVMA()
	{
		VmaVulkanFunctions vmaFuncInfo{};
		VmaAllocatorCreateInfo vmaAllocInfo
		{
			.flags = 0,
			.physicalDevice = m_PhysicalDevice,
			.device = m_Device,
			.pVulkanFunctions = &vmaFuncInfo,
			.instance = m_Instance,
			.vulkanApiVersion = m_Config.ApiVersion == VulkanVersion::Version_1_4 ? VK_API_VERSION_1_4 : VK_API_VERSION_1_3
		};

		VK_CHECK(vmaImportVulkanFunctionsFromVolk(&vmaAllocInfo, &vmaFuncInfo));

		VK_CHECK(vmaCreateAllocator(&vmaAllocInfo, &m_VmaAllocator));
	}

	bool ShaderCompiler::Compile(std::string_view shaderSource, const char* entryPointName, std::vector<uint8_t>* outSPIRV)
	{
		if (!outSPIRV || !entryPointName)
			return false;

		outSPIRV->clear();

		if (!m_GlobalSession)
		{
			if (SLANG_FAILED(slang::createGlobalSession(m_GlobalSession.writeRef())))
			{
				std::println(stderr, "Failed to create Slang global session!");
				return false;
			}
		}

		const std::vector<slang::CompilerOptionEntry> compilerOptions {};

		const slang::TargetDesc targetDesc
		{
			.format = SLANG_SPIRV,
			.profile = m_GlobalSession->findProfile("spirv_1_6"),
			.compilerOptionEntries = compilerOptions.data(),
			.compilerOptionEntryCount = static_cast<uint32_t>(compilerOptions.size()),
		};

		const slang::SessionDesc sessionDesc
		{
			.targets = &targetDesc,
			.targetCount = 1,
		};

		Slang::ComPtr<slang::ISession> session;
		if (SLANG_FAILED(m_GlobalSession->createSession(sessionDesc, session.writeRef())))
		{
			std::println(stderr, "Failed to create Slang session!");
			return false;
		}

		const std::string source(shaderSource);
		Slang::ComPtr<slang::IModule> module;
		{
			Slang::ComPtr<slang::IBlob> diagnosticBlob;
			module = session->loadModuleFromSourceString("", "", source.c_str(), diagnosticBlob.writeRef());
			if (diagnosticBlob)
			{
				std::println("{}", static_cast<const char*>(diagnosticBlob->getBufferPointer()));
			}
			if (!module)
			{
				std::println(stderr, "Failed to load Slang shader module!");
				return false;
			}
		}

		Slang::ComPtr<slang::IEntryPoint> entryPoint;

		if (SLANG_FAILED(module->findEntryPointByName(entryPointName, entryPoint.writeRef())))
		{
			std::println(stderr, "Entry point '{}' not found", entryPointName);
			return false;
		}

		std::vector<slang::IComponentType*> componentTypes;
		componentTypes.push_back(module);
		componentTypes.push_back(entryPoint);

		Slang::ComPtr<slang::IComponentType> composedProgram;
		{
			Slang::ComPtr<slang::IBlob> diagnosticBlob;
			SlangResult result = session->createCompositeComponentType(
				componentTypes.data(),
				componentTypes.size(),
				composedProgram.writeRef(),
				diagnosticBlob.writeRef());
			if (diagnosticBlob)
			{
				std::println(stderr, "{}", static_cast<const char*>(diagnosticBlob->getBufferPointer()));
			}
			if (SLANG_FAILED(result))
			{
				std::println(stderr, "Failed to compose Slang shader program!");
				return false;
			}
		};

		Slang::ComPtr<slang::IComponentType> linkedProgram;
		{
			Slang::ComPtr<slang::IBlob> diagnosticBlob;
			SlangResult result = composedProgram->link(linkedProgram.writeRef(), diagnosticBlob.writeRef());
			if (diagnosticBlob)
			{
				std::println(stderr, "{}", static_cast<const char*>(diagnosticBlob->getBufferPointer()));
			}
			if (SLANG_FAILED(result))
			{
				std::println(stderr, "Failed to link Slang program!");
				return false;
			}
		}

		Slang::ComPtr<slang::IBlob> spirvCode;
		{
			Slang::ComPtr<slang::IBlob> diagnosticBlob;
			const int entryPointIndex { 0 };
			const SlangResult result = linkedProgram->getEntryPointCode(entryPointIndex, 0, spirvCode.writeRef(), diagnosticBlob.writeRef());
			if (diagnosticBlob)
			{
				std::println(stderr, "{}", static_cast<const char*>(diagnosticBlob->getBufferPointer()));
			}
			if (SLANG_FAILED(result) || !spirvCode)
			{
				std::println(stderr, "Failed to generate SPIR-V!");
				return false;
			}
		}

		const auto* ptr = static_cast<const uint8_t*>(spirvCode->getBufferPointer());
		*outSPIRV = std::vector<uint8_t>(ptr, ptr + spirvCode->getBufferSize());

		return true;
	}

	bool ShaderCompiler::Compile(const std::filesystem::path& shaderPath, const char* entryPointName, std::vector<uint8_t>* outSPIRV)
	{
		if (!outSPIRV || !entryPointName)
			return false;

		outSPIRV->clear();

		std::ifstream file(shaderPath, std::ios::binary);

		if (!file)
		{
			std::println(stderr, "Failed to open shader file: {}", shaderPath.string());
			return false;
		}

		const std::string source
		{
			std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()
		};

		if (file.bad() || source.empty())
		{
			std::println(stderr, "Failed to read shader file: {}", shaderPath.string());
			return false;
		}

		return Compile(std::string_view(source), entryPointName, outSPIRV);
	}

	uint32_t VulkanContext::CreateShaderModule(const ShaderModuleSpecification& spec)
	{
		std::vector<uint8_t> spirv;

		if (spec.Source.empty() == spec.FilePath.empty())
		{
			std::println(stderr, "Specify either shader source or a shader file path!");
			return UINT32_MAX;
		}

		const bool compiled = !spec.FilePath.empty() ? m_ShaderCompiler.Compile(spec.FilePath, spec.EntryPointName, &spirv) : m_ShaderCompiler.Compile(spec.Source, spec.EntryPointName, &spirv);

		if (!compiled)
		{
			std::println(stderr, "Failed to compile shader '{}'", spec.EntryPointName);
			return UINT32_MAX;
		}

		ShaderModule module = CreateShaderModuleFromSPIRV(spirv.data(), spirv.size());

		if (!module.CreateInfo.pCode)
		{
			std::println(stderr, "Failed to create shader '{}'", spec.EntryPointName);
			return UINT32_MAX;
		}

		m_ShaderModules.push_back(module);

		return static_cast<uint32_t>(m_ShaderModules.size() - 1);
	}

	ShaderModule VulkanContext::CreateShaderModuleFromSPIRV(const void* spirv, size_t numBytes)
	{
		if (!spirv || !numBytes || numBytes % sizeof(uint32_t) != 0)
			return {};

		auto code = std::make_unique<uint32_t[]>(numBytes / sizeof(uint32_t));
		std::memcpy(code.get(), spirv, numBytes);

		ShaderModule module{};
		module.CreateInfo.codeSize = numBytes;
		module.CreateInfo.pCode = code.get();

		m_ShaderCode.push_back(std::move(code));

		return module;
	}

	uint32_t VulkanContext::CreateGraphicsPipeline(const GraphicsPipelineSpecification& spec)
	{
		if (spec.VertexShader >= m_ShaderModules.size() || spec.FragmentShader >= m_ShaderModules.size())
		{
			std::println(stderr, "Invalid graphics shader index!");
			return UINT32_MAX;
		}

		GraphicsPipeline pipeline { .Spec = spec };

		const VkPipelineLayoutCreateInfo pipelineLayoutInfo
		{
			.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
			.setLayoutCount = 0,
			.pushConstantRangeCount = 0,
		};
		if (vkCreatePipelineLayout(m_Device, &pipelineLayoutInfo, nullptr, &pipeline.PipelineLayout) != VK_SUCCESS)
		{
			std::println(stderr, "Failed to create the pipeline layout!");
			return UINT32_MAX;
		}

		const ShaderModule& vertexShader = m_ShaderModules[spec.VertexShader];
		const ShaderModule& fragmentShader = m_ShaderModules[spec.FragmentShader];

		std::vector<VkPipelineShaderStageCreateInfo> shaderStages
		{
			{
				.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
				.pNext = &vertexShader.CreateInfo,
				.stage = VK_SHADER_STAGE_VERTEX_BIT,
				.module = VK_NULL_HANDLE,
				.pName = "main" // Slang emits "main" by default
			},
			{
				.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
				.pNext = &fragmentShader.CreateInfo,
				.stage = VK_SHADER_STAGE_FRAGMENT_BIT,
				.module = VK_NULL_HANDLE,
				.pName = "main" // Slang emits "main" by default
			}
		};

		const VkPipelineVertexInputStateCreateInfo vertexInputInfo
		{
			.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO,
		};

		const VkPipelineInputAssemblyStateCreateInfo inputAssemblyInfo
		{
			.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO,
			.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST,
		};

		const VkPipelineDepthStencilStateCreateInfo depthStencilInfo
		{
			.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO,
			.depthTestEnable = VK_FALSE,
			.depthWriteEnable = VK_FALSE,
			.depthCompareOp = VK_COMPARE_OP_LESS,
			.stencilTestEnable = VK_FALSE
		};

		VkPipelineViewportStateCreateInfo viewportInfo
		{
			.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO,
			.viewportCount = 1,
			.pViewports = nullptr,
			.scissorCount = 1,
			.pScissors = nullptr
		};

		VkPipelineRasterizationStateCreateInfo rasterInfo
		{
			.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO,
			.polygonMode = VK_POLYGON_MODE_FILL,
			.cullMode = VK_CULL_MODE_NONE,
			.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE,
			.lineWidth = 1.0f,
		};

		VkPipelineMultisampleStateCreateInfo multiSampleInfo
		{
			.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO,
			.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT,
		};

		VkPipelineColorBlendAttachmentState attachState
		{
			.blendEnable = VK_FALSE,
			.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT,
		};
		VkPipelineColorBlendStateCreateInfo blendInfo
		{
			.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO,
			.attachmentCount = 1,
			.pAttachments = &attachState,
		};

		std::vector<VkDynamicState> dynamicState
		{
			VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR
		};
		VkPipelineDynamicStateCreateInfo dynamicStateInfo
		{
			.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO,
			.dynamicStateCount = static_cast<uint32_t>(dynamicState.size()),
			.pDynamicStates = dynamicState.data()
		};

		VkPipelineRenderingCreateInfo renderInfo
		{
			.sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO,
			.colorAttachmentCount = 1,
			.pColorAttachmentFormats = &m_SwapChain->GetSurfaceFormat().format,
			.depthAttachmentFormat = VK_FORMAT_UNDEFINED, // TODO: Depth image format
		};

		const VkGraphicsPipelineCreateInfo GraphicsPipelineInfo
		{
			.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO,
			.pNext = &renderInfo,
			.flags = 0,
			.stageCount = static_cast<uint32_t>(shaderStages.size()),
			.pStages = shaderStages.data(),
			.pVertexInputState = &vertexInputInfo,
			.pInputAssemblyState = &inputAssemblyInfo,
			.pTessellationState = nullptr,
			.pViewportState = &viewportInfo,
			.pRasterizationState = &rasterInfo,
			.pMultisampleState = &multiSampleInfo,
			.pDepthStencilState = &depthStencilInfo,
			.pColorBlendState = &blendInfo,
			.pDynamicState = &dynamicStateInfo,
			.layout = pipeline.PipelineLayout,
			.renderPass = VK_NULL_HANDLE, // Dynamic Rendering is used
		};

		VK_CHECK(vkCreateGraphicsPipelines(m_Device, VK_NULL_HANDLE, 1, &GraphicsPipelineInfo, nullptr, &pipeline.Pipeline));

		m_GraphicsPipelines.push_back(pipeline);

		return static_cast<uint32_t>(m_GraphicsPipelines.size() - 1);
	}

	uint32_t VulkanContext::CreateComputePipeline(const ComputePipelineSpecification& spec)
	{
		if (spec.ComputeShader >= m_ShaderModules.size())
		{
			std::println(stderr, "Invalid compute shader index!");
			return UINT32_MAX;
		}

		ComputePipeline pipeline { .Spec = spec };

		const VkPipelineLayoutCreateInfo pipelineLayoutInfo
		{
			.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
			.setLayoutCount = 0,
			.pushConstantRangeCount = 0,
		};
		if (vkCreatePipelineLayout(m_Device, &pipelineLayoutInfo, nullptr, &pipeline.PipelineLayout) != VK_SUCCESS)
		{
			std::println(stderr, "Failed to create the pipeline layout!");
			return UINT32_MAX;
		}

		const ShaderModule& shader = m_ShaderModules[spec.ComputeShader];

		const VkPipelineShaderStageCreateInfo shaderStageInfo
		{
			.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
			.pNext = &shader.CreateInfo,
			.stage = VK_SHADER_STAGE_COMPUTE_BIT,
			.module = VK_NULL_HANDLE,
			.pName = "main", // Slang emits "main" by default
		};

		const VkComputePipelineCreateInfo computePipelineInfo
		{
			.sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO,
			.stage = shaderStageInfo,
			.layout = pipeline.PipelineLayout
		};

		VK_CHECK(vkCreateComputePipelines(m_Device, VK_NULL_HANDLE, 1, &computePipelineInfo, nullptr, &pipeline.Pipeline));

		m_ComputePipelines.push_back(pipeline);

		return static_cast<uint32_t>(m_ComputePipelines.size() - 1);
	}

	void VulkanContext::CreateSwapChain()
	{
		if (m_Device == VK_NULL_HANDLE)
			return;

		int width { 0 };
		int height { 0 };

		if (!SDL_GetWindowSizeInPixels(m_Window, &width, &height))
		{
			std::println(stderr, "Failed to get window size: {}", SDL_GetError());
			return;
		}

		if (width <= 0 || height <= 0)
			return;

		if (m_SwapChain)
		{
			if (vkDeviceWaitIdle(m_Device) != VK_SUCCESS)
				return;

			m_SwapChain.reset();
		}

		m_SwapChain = std::make_unique<VulkanSwapChain>(*this, static_cast<uint32_t>(width), static_cast<uint32_t>(height));
	}

	VkSurfaceFormatKHR VulkanSwapChain::ChooseSurfaceFormat() const
	{
		uint32_t formatCount = 0;
		vkGetPhysicalDeviceSurfaceFormatsKHR(m_Context.m_PhysicalDevice, m_Context.m_Surface, &formatCount, nullptr);
		std::vector<VkSurfaceFormatKHR> formats(formatCount);
		vkGetPhysicalDeviceSurfaceFormatsKHR(m_Context.m_PhysicalDevice, m_Context.m_Surface, &formatCount, formats.data());

		for (const auto& format : formats)
		{
			if (format.format == VK_FORMAT_B8G8R8A8_UNORM && format.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR)
			{
				return format;
			}
		}

		return formats[0]; // a surface always reports at least one format
	}

	VkPresentModeKHR VulkanSwapChain::ChoosePresentMode() const
	{
		uint32_t modeCount = 0;
		vkGetPhysicalDeviceSurfacePresentModesKHR(m_Context.m_PhysicalDevice, m_Context.m_Surface, &modeCount, nullptr);
		std::vector<VkPresentModeKHR> modes(modeCount);
		vkGetPhysicalDeviceSurfacePresentModesKHR(m_Context.m_PhysicalDevice, m_Context.m_Surface, &modeCount, modes.data());

		for (const auto& mode : modes)
		{
			if (mode == VK_PRESENT_MODE_FIFO_KHR)
			{
				return mode;
			}
		}

		return VK_PRESENT_MODE_FIFO_KHR;
	}

	VulkanSwapChain::VulkanSwapChain(VulkanContext& context, uint32_t width, uint32_t height)
		: m_Context(context), m_Device(context.m_Device), m_GraphicsQueue(m_Context.m_DeviceQueues.GraphicsQueue), m_Width(width), m_Height(height)
	{
		m_SurfaceFormat = ChooseSurfaceFormat();
		m_PresentMode = ChoosePresentMode();

		VkSurfaceCapabilitiesKHR surfaceCaps{};
		VK_CHECK(vkGetPhysicalDeviceSurfaceCapabilitiesKHR(context.m_PhysicalDevice, context.m_Surface, &surfaceCaps));

		uint32_t requestedImageCount = std::max(2u, surfaceCaps.minImageCount);
		if (surfaceCaps.maxImageCount > 0)
		{
			requestedImageCount = std::min(requestedImageCount, surfaceCaps.maxImageCount);
		}

		m_Width = std::clamp(width, surfaceCaps.minImageExtent.width, surfaceCaps.maxImageExtent.width);
		m_Height = std::clamp(height, surfaceCaps.minImageExtent.height, surfaceCaps.maxImageExtent.height);

		const VkSwapchainCreateInfoKHR swapchainInfo
		{
			.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR,
			.surface = context.m_Surface,
			.minImageCount = requestedImageCount,
			.imageFormat = m_SurfaceFormat.format,
			.imageColorSpace = m_SurfaceFormat.colorSpace,
			.imageExtent = { .width = m_Width, .height = m_Height },
			.imageArrayLayers = 1,
			.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT,
			.preTransform = surfaceCaps.currentTransform,
			.compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR,
			.presentMode = m_PresentMode
		};

		VK_CHECK(vkCreateSwapchainKHR(m_Device, &swapchainInfo, nullptr, &m_SwapChain));

		uint32_t imageCount = 0;
		VK_CHECK(vkGetSwapchainImagesKHR(m_Device, m_SwapChain, &imageCount, nullptr));
		m_Images.resize(imageCount);
		VK_CHECK(vkGetSwapchainImagesKHR(m_Device, m_SwapChain, &imageCount, m_Images.data()));

		m_ImageViews.resize(imageCount);

		for (size_t i = 0; i < m_Images.size(); ++i)
		{
			const VkImageViewCreateInfo imageViewInfo
			{
				.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
				.image = m_Images[i],
				.viewType = VK_IMAGE_VIEW_TYPE_2D,
				.format = m_SurfaceFormat.format,
				.subresourceRange
				{
					.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
					.baseMipLevel = 0,
					.levelCount = 1,
					.baseArrayLayer = 0,
					.layerCount = 1
				}
			};

			VK_CHECK(vkCreateImageView(m_Device, &imageViewInfo, nullptr, &m_ImageViews[i]));
		}

		m_PresentSemaphores.resize(m_Images.size());
		for (VkSemaphore &semaphore : m_PresentSemaphores)
		{
			VkSemaphoreCreateInfo semaphoreInfo { .sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO };
			VK_CHECK(vkCreateSemaphore(m_Device, &semaphoreInfo, nullptr, &semaphore));
		}

		std::println("Swapchain created: {}x{}", m_Width, m_Height);
	}

	VulkanSwapChain::~VulkanSwapChain()
	{
		for (VkSemaphore semaphore : m_PresentSemaphores)
		{
			if (semaphore != VK_NULL_HANDLE)
				vkDestroySemaphore(m_Device, semaphore, nullptr);
		}

		for (VkImageView imageView : m_ImageViews)
		{
			if (imageView != VK_NULL_HANDLE)
				vkDestroyImageView(m_Device, imageView, nullptr);
		}

		if (m_SwapChain != VK_NULL_HANDLE)
			vkDestroySwapchainKHR(m_Device, m_SwapChain, nullptr);

		std::println("Swapchain destroyed!");
	}

	VkResult VulkanSwapChain::AcquireNextImage(VkSemaphore acquireSemaphore)
	{
		return vkAcquireNextImageKHR(m_Device, m_SwapChain, UINT64_MAX, acquireSemaphore, VK_NULL_HANDLE, &m_CurrentImageIndex);
	}

	VkResult VulkanSwapChain::Present()
	{
		const VkPresentInfoKHR presentInfo
		{
			.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR,
			.waitSemaphoreCount = 1,
			.pWaitSemaphores = &m_PresentSemaphores[m_CurrentImageIndex], // render work completed semaphore
			.swapchainCount = 1,
			.pSwapchains = &m_SwapChain,
			.pImageIndices = &m_CurrentImageIndex
		};

		return vkQueuePresentKHR(m_GraphicsQueue, &presentInfo);
	}

	void VulkanContext::CreateSyncResources()
	{
		const VkSemaphoreTypeCreateInfo semaphoreTypeInfo
		{
			.sType = VK_STRUCTURE_TYPE_SEMAPHORE_TYPE_CREATE_INFO,
			.semaphoreType = VK_SEMAPHORE_TYPE_TIMELINE,
			.initialValue = MaxFramesInFlight,
		};
		const VkSemaphoreCreateInfo semaphoreInfo
		{
			.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO,
			.pNext = &semaphoreTypeInfo
		};
		VK_CHECK(vkCreateSemaphore(m_Device, &semaphoreInfo, nullptr, &m_TimelineSemaphore));

		for (FrameData& frame : m_FrameResources)
		{
			const VkSemaphoreCreateInfo semaphoreInfo { .sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO };
			VK_CHECK(vkCreateSemaphore(m_Device, &semaphoreInfo, nullptr, &frame.AcquireSemaphore));
		}
	}

	void VulkanContext::CreateCommandBuffers()
	{
		for (FrameData& frame : m_FrameResources)
		{
			const VkCommandPoolCreateInfo poolInfo
			{
				.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
				.queueFamilyIndex = m_DeviceQueues.GraphicsQueueFamilyIndex
			};
			VK_CHECK(vkCreateCommandPool(m_Device, &poolInfo, nullptr, &frame.CommandPool));

			const VkCommandBufferAllocateInfo allocateInfo
			{
				.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
				.commandPool = frame.CommandPool,
				.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY,
				.commandBufferCount = 1
			};
			VK_CHECK(vkAllocateCommandBuffers(m_Device, &allocateInfo, &frame.CommandBuffer));
		}
	}
}
