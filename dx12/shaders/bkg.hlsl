struct VertexOut
{
    float4 PositionH : SV_Position;
    float3 Direction : TEXCOORD0;
};

VertexOut VS(VertexIn vin)
{
    VertexOut vout;
    float4 positionW = mul(gWorld, float4(vin.Position, 1.0)) + float4(gEyePosition.xyz, 0.0);
    vout.PositionH = mul(gViewProjection, positionW);
    vout.Direction = vin.Position;
    return vout;
}
