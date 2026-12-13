struct VertexData
{
	float4 Position : SV_Position;
	float3 Color : COLOR0;
};

static const float2 Positions[3] =
{
	float2( 0.0, -0.5),
	float2( 0.5,  0.5),
	float2(-0.5,  0.5)
};

static const float3 Colors[3] =
{
	float3(1.0, 0.0, 0.0),
	float3(0.0, 1.0, 0.0),
	float3(0.0, 0.0, 1.0)
};

[shader("vertex")]
VertexData vertexMain(uint vertexID : SV_VertexID)
{
	VertexData output;
	output.Position = float4(Positions[vertexID], 0.0, 1.0);
	output.Color = Colors[vertexID];
	return output;
}

[shader("fragment")]
float4 fragmentMain(VertexData input) : SV_Target
{
	return float4(input.Color, 1.0);
}