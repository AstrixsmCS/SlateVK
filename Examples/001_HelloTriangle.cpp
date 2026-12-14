#include "SlateApp.hpp"

#include <Slate/Slate.hpp>

int main()
{
	constexpr const char* shaderSource = R"(
		[shader("compute")]
		[numthreads(1, 1, 1)]
		void computeMain()
		{}
	)";

	SlateApp app({
		.Title = "SlateVK - Hello Triangle",
		.Width = 1600,
		.Height = 900,
		.Mode = WindowMode::Windowed,
		.Resizable = true
	});

	if (!app.IsRunning())
		return 1;

	app.CenterWindow();

	const Slate::ContextConfig config
	{
		.ApiVersion = Slate::VulkanVersion::Version_1_4,
		.EnableValidation = true,
		.EnableGpuValidation = false,
		.EnableSyncValidation = true
	};

	auto context = Slate::CreateContext(app.GetNativeWindow(), config);

	if (!context)
		return 1;

	const uint32_t computeShader = context->CreateShaderModule({ .Source = shaderSource, .EntryPointName = "computeMain" });
	const uint32_t vertexShader = context->CreateShaderModule({ .FilePath = "Assets/Shaders/Triangle.slang", .EntryPointName = "vertexMain" });
	const uint32_t fragmentShader = context->CreateShaderModule({ .FilePath = "Assets/Shaders/Triangle.slang", .EntryPointName = "fragmentMain" });

	const uint32_t computePipeline = context->CreateComputePipeline({ .ComputeShader = computeShader });
	const uint32_t graphicsPipeline = context->CreateGraphicsPipeline({ .VertexShader = vertexShader, .FragmentShader = fragmentShader });

	while (app.IsRunning())
	{
		app.ProcessEvents();

		if (!context->BeginFrame())
			continue;

		auto& commandBuffer = context->GetCommandBuffer();

		commandBuffer.BeginRendering();
		commandBuffer.BindGraphicsPipeline(graphicsPipeline);
		commandBuffer.Draw(3);
		commandBuffer.EndRendering();

		context->EndFrame();
	}

	return 0;
}
