#include "SlateApp.hpp"

#include <Slate/Slate.hpp>

#include <print>

int main()
{
	constexpr const char* shaderSource = R"(
		struct VertexData
		{
			float4 position : SV_Position;
		};

		[shader("compute")]
		[numthreads(1, 1, 1)]
		void computeMain()
		{}

		[shader("vertex")]
		VertexData vertexMain()
		{
			VertexData output;
			output.position = float4(0.0, 0.0, 0.0, 1.0);
			return output;
		}

		[shader("fragment")]
		float4 fragmentMain() : SV_Target
		{
			return float4(1.0, 0.0, 0.0, 1.0);
		}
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
	const uint32_t vertexShader = context->CreateShaderModule({ .Source = shaderSource, .EntryPointName = "vertexMain" });
	const uint32_t fragmentShader = context->CreateShaderModule({ .Source = shaderSource, .EntryPointName = "fragmentMain" });

	const uint32_t computePipeline = context->CreateComputePipeline({ .ComputeShader = computeShader });
	const uint32_t graphicsPipeline = context->CreateGraphicsPipeline({ .VertexShader = vertexShader, .FragmentShader = fragmentShader });

	// TODO: This is the eventual goal for SlateVK's rendering API.
	// Keep command recording and submission simple
	while (app.IsRunning())
	{
		app.ProcessEvents();

		// auto& commandBuffer = context->AcquireCommandBuffer();
		// commandBuffer.BeginRendering();
		// commandBuffer.BindGraphicsPipeline();
		// commandBuffer.Draw(3);
		// commandBuffer.EndRendering();
		// Context->Submit(commandBuffer);
	}

	return 0;
}
