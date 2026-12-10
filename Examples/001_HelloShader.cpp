
#include "SlateApp.hpp"

#include <Slate/Slate.hpp>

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
		.Title = "SlateVK - Hello Shader",
		.Width = 1600,
		.Height = 900,
		.Mode = WindowMode::Windowed,
		.Resizable = true
	});

	if (!app.IsRunning())
		return 1;

	app.CenterWindow();

	Slate::ContextConfig config
	{
		.ApiVersion = Slate::VulkanVersion::Version_1_4,
		.EnableValidation = true,
		.EnableGpuValidation = false,
		.EnableSyncValidation = true
	};

	auto context = Slate::CreateContext(app.GetNativeWindow(), config);

	if (!context)
		return -1;

	context->CreateShaderModule({ .Source = shaderSource, .EntryPointName = "computeMain" });
	context->CreateShaderModule({ .Source = shaderSource, .EntryPointName = "vertexMain" });
	context->CreateShaderModule({ .Source = shaderSource, .EntryPointName = "fragmentMain" });

	while (app.IsRunning())
	{
		app.ProcessEvents();
	}

	return 0;
}
