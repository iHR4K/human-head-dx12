struct VertexOut
{
    float4 PositionH : SV_Position;
};

VertexOut VS(VertexIn vin)
{
    VertexOut vout;
    float4 positionW = mul(gWorld, float4(vin.Position, 1.0));
    vout.PositionH = mul(gViewProjection, positionW);
    return vout;
}

float4 PS(VertexOut pin) : SV_Target
{
    return float4(0, 0, 0, 1);
}
