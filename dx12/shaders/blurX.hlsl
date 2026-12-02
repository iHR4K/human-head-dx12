struct VertexOut
{
    float4 PositionH         : SV_Position;
    float2 TextureCoordinate : TEXCOORD0;
};

float4 PS(VertexOut pin) : SV_Target
{
    float2 stretch = gStretchTexture.Sample(gsamLinearClamp, pin.TextureCoordinate).xy;
    float step = gPassScale.x * stretch.x / 1024.0;
    return blur7(gInputTexture, pin.TextureCoordinate, float2(step, 0.0));
}
