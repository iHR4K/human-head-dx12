struct VertexOut
{
    float4 PositionH         : SV_Position;
    float2 TextureCoordinate : TEXCOORD0;
};

float4 PS(VertexOut pin) : SV_Target
{
    float step = 0.017 * gPassScale.x;
    return blur7(gInputTexture, pin.TextureCoordinate, float2(0.0, step));
}
