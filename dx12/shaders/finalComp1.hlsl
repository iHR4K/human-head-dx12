struct VertexOut
{
    float4 PositionH         : SV_Position;
    float2 TextureCoordinate : TEXCOORD0;
};

float4 PS(VertexOut pin) : SV_Target
{
    float2 uv = pin.TextureCoordinate;
    float4 tap0 = gInputTexture.Sample(gsamLinearClamp, uv);
    float fixedTexelSize = 0.3 * (1.0 / 1440.0);
    float4 tap1 = gInputTexture.Sample(gsamLinearClamp, uv + fixedTexelSize * float2( 0.4,  0.9));
    float4 tap2 = gInputTexture.Sample(gsamLinearClamp, uv + fixedTexelSize * float2(-0.4, -0.9));
    float4 tap3 = gInputTexture.Sample(gsamLinearClamp, uv + fixedTexelSize * float2(-0.9,  0.4));
    float4 tap4 = gInputTexture.Sample(gsamLinearClamp, uv + fixedTexelSize * float2( 0.9, -0.4));
    float4 color = 0.2 * (tap0 + tap1 + tap2 + tap3 + tap4);

    float step = 0.017 * gPassScale.x;
    float4 bloomSum = blur7(gBloomTexture2, uv, float2(0.0, step));
    float4 bloom1Tap = gBloomTexture1.Sample(gsamLinearClamp, uv);
    color.xyz += bloomSum.xyz * 0.3182 + 0.0776565 * bloom1Tap.xyz;
    return float4(pow(saturate(color.xyz), gOutputGamma.x), 1.0);
}
