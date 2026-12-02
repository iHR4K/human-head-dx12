struct VertexOut
{
    float4 PositionH         : SV_Position;
    float2 TextureCoordinate : TEXCOORD0;
};

VertexOut VS(VertexIn vin)
{
    VertexOut vout;
    vout.PositionH = float4(vin.Position, 1.0);
    vout.TextureCoordinate = float2(vin.TextureCoordinate.x, 1.0 - vin.TextureCoordinate.y);
    return vout;
}
