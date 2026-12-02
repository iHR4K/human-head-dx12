struct VertexOut
{
    float4 PositionH : SV_Position;
    float3 Direction : TEXCOORD0;
};

float4 PS(VertexOut pin) : SV_Target
{
    float4 color = gInputTexture.Sample(gsamLinearClamp, pin.Direction);
    return gSkyScale.x * color * gSkyScale.x * color;
}
