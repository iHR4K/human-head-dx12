struct VertexOut
{
    float4 PositionH         : SV_Position;
    float2 TextureCoordinate : TEXCOORD0;
};

float4 PS(VertexOut pin) : SV_Target
{
    float step = 0.017 / 1.777 * gPassScale.x;
    return blur7(gInputTexture, pin.TextureCoordinate, float2(step, 0.0));
}
