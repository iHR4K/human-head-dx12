struct VertexOut
{
    float4 PositionH          : SV_Position;
    float2 TextureCoordinate  : TEXCOORD0;
    float3 PositionW          : TEXCOORD1;
    float4 ShadowPositionH0   : TEXCOORD2;
    float4 ShadowPositionH1   : TEXCOORD3;
};

VertexOut VS(VertexIn vin)
{
    VertexOut vout;
    vout.PositionH = float4(vin.TextureCoordinate.x * 2.0 - 1.0, 1.0 - vin.TextureCoordinate.y * 2.0, 0.0, 1.0);
    float4 positionW = mul(gWorld, float4(vin.Position, 1.0));
    vout.PositionW = positionW.xyz;
    vout.ShadowPositionH0 = mul(gShadowTransform0, positionW);
    vout.ShadowPositionH1 = mul(gShadowTransform1, positionW);
    vout.TextureCoordinate = vin.TextureCoordinate;
    return vout;
}

float4 PS(VertexOut pin) : SV_Target
{
    float3 L0 = normalize(gLightPosition0.xyz - pin.PositionW);
    float3 L1 = normalize(gLightPosition1.xyz - pin.PositionW);
    float shadow0 = shadow4(gShadowTexture0, pin.ShadowPositionH0, -3.0);
    float shadow1 = shadow4(gShadowTexture1, pin.ShadowPositionH1, -3.0);

    float3 objNormal = gNormalTexture.Sample(gsamLinearClamp, pin.TextureCoordinate).xyz * 2.0 - 1.0;
    float3 N = normalize(vecMul(gWorld, objNormal));

    float bumpDot0 = dot(N, L0);
    float bumpDot1 = dot(N, L1);
    float atten0 = 600.0 * 600.0 / dot(gLightPosition0.xyz - pin.PositionW, gLightPosition0.xyz - pin.PositionW);
    float atten1 = 600.0 * 600.0 / dot(gLightPosition1.xyz - pin.PositionW, gLightPosition1.xyz - pin.PositionW);
    float3 light0 = shadow0 * atten0;
    float3 light1 = shadow1 * atten1;

    float4 specTap = gSpecularTexture.Sample(gsamLinearClamp, pin.TextureCoordinate);
    float roughness = specTap.w * 0.09 + 0.23;
    float rho_s = specTap.x * 0.16 + 0.18;

    float3 Li0cosi = saturate(bumpDot0) * light0;
    float3 Li1cosi = saturate(bumpDot1) * light1;
    float3 rho_dt0 = 1.0 - rho_s * gRhoDTexture.Sample(gsamLinearClamp, float2(bumpDot0, roughness)).x;
    float3 rho_dt1 = 1.0 - rho_s * gRhoDTexture.Sample(gsamLinearClamp, float2(bumpDot1, roughness)).x;
    float3 E0 = Li0cosi * rho_dt0;
    float3 E1 = Li1cosi * rho_dt1;

    float3 albedo = pow(gAlbedoTexture.Sample(gsamLinearClamp, pin.TextureCoordinate).xyz, 2.2);
    float3 diffuseContrib = pow(albedo, gDiffuseMix.x) * (E0 + E1);
    return float4(diffuseContrib, 1.0);
}
