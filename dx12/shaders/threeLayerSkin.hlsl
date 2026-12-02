struct VertexOut
{
    float4 PositionH          : SV_Position;
    float3 PositionW          : TEXCOORD0;
    float2 TextureCoordinate  : TEXCOORD4;
    float4 ShadowPositionH0   : TEXCOORD5;
    float4 ShadowPositionH1   : TEXCOORD6;
};

VertexOut VS(VertexIn vin)
{
    VertexOut vout;
    float4 positionW = mul(gWorld, float4(vin.Position, 1.0));
    vout.PositionH = mul(gViewProjection, positionW);
    vout.PositionW = positionW.xyz;
    vout.TextureCoordinate = vin.TextureCoordinate;
    vout.ShadowPositionH0 = mul(gShadowTransform0, positionW);
    vout.ShadowPositionH1 = mul(gShadowTransform1, positionW);
    return vout;
}

float4 PS(VertexOut pin) : SV_Target
{
    float3 L0 = normalize(gLightPosition0.xyz - pin.PositionW);
    float3 L1 = normalize(gLightPosition1.xyz - pin.PositionW);
    float shadow0 = shadow4(gShadowTexture0, pin.ShadowPositionH0, -3.0);
    float shadow1 = shadow4(gShadowTexture1, pin.ShadowPositionH1, -3.0);
    float atten0 = 600.0 * 600.0 / dot(gLightPosition0.xyz - pin.PositionW, gLightPosition0.xyz - pin.PositionW);
    float atten1 = 600.0 * 600.0 / dot(gLightPosition1.xyz - pin.PositionW, gLightPosition1.xyz - pin.PositionW);

    float3 objNormal = gNormalTexture.Sample(gsamLinearClamp, pin.TextureCoordinate).xyz * 2.0 - 1.0;
    float3 N = normalize(vecMul(gWorld, objNormal));

    float bumpDot0 = dot(N, L0);
    float bumpDot1 = dot(N, L1);

    float3 light0 = shadow0 * atten0;
    float3 light1 = shadow1 * atten1;

    float3 V = normalize(gEyePosition.xyz - pin.PositionW);

    float4 specTap = gSpecularTexture.Sample(gsamLinearClamp, pin.TextureCoordinate);
    float roughness = specTap.w * 0.09 + 0.23;
    float rho_s = specTap.x * 0.16 + 0.18;
    rho_s *= (specTap.x > 0.1) ? 1.0 : 0.0;

    float3 E0 = saturate(bumpDot0) * light0;
    float3 E1 = saturate(bumpDot1) * light1;

    float3 albedo = pow(gAlbedoTexture.Sample(gsamLinearClamp, pin.TextureCoordinate).xyz, gAlbedoGamma.x);

    float3 diffuseLight = gGaussWeight[0].xyz * pow(albedo, gDiffuseMix.x) * (E0 + E1);

    float3 b0 = gBlurTexture0.Sample(gsamLinearClamp, pin.TextureCoordinate).xyz;
    float3 b1 = gBlurTexture1.Sample(gsamLinearClamp, pin.TextureCoordinate).xyz;
    float3 b2 = gBlurTexture2.Sample(gsamLinearClamp, pin.TextureCoordinate).xyz;
    float3 b3 = gBlurTexture3.Sample(gsamLinearClamp, pin.TextureCoordinate).xyz;
    float3 b4 = gBlurTexture4.Sample(gsamLinearClamp, pin.TextureCoordinate).xyz;
    diffuseLight += gGaussWeight[1].xyz * b0 + gGaussWeight[2].xyz * b1 + gGaussWeight[3].xyz * b2 + gGaussWeight[4].xyz * b3 + gGaussWeight[5].xyz * b4;

    float3 norm2 = gGaussWeight[0].xyz + gGaussWeight[1].xyz + gGaussWeight[2].xyz + gGaussWeight[3].xyz + gGaussWeight[4].xyz + gGaussWeight[5].xyz;
    diffuseLight /= norm2;
    diffuseLight *= pow(float3(141.0 / 255.0, 97.0 / 255.0, 70.0 / 255.0), 2.2) * lerp(albedo / gSpecularColor.xyz, 1.0, gAlbedoLerp.x);
    diffuseLight *= gDiffuseTweak.xyz * gDiffuseBrightness.x;

    float finalScale = 1.0 / PI;
    float3 finalLight = diffuseLight * finalScale;

    if (bumpDot0 > 0.0)
    {
        float3 h0 = L0 + V;
        float3 H0 = normalize(h0);
        float cosnh0 = dot(H0, N);
        float pH0 = pow(2.0 * gRhoDTexture.Sample(gsamLinearClamp, float2(cosnh0, roughness)).y, 10.0);
        float coseh0 = dot(H0, V);
        float Ff0 = term2(coseh0, 0.02777778);
        float spec0 = bumpDot0 * rho_s * max(pH0 * Ff0 / dot(h0, h0), 0.0);
        finalLight += gSpecularAmount.x * light0 * spec0;
    }
    if (bumpDot1 > 0.0)
    {
        float3 h1 = L1 + V;
        float3 H1 = normalize(h1);
        float cosnh1 = dot(H1, N);
        float pH1 = pow(2.0 * gRhoDTexture.Sample(gsamLinearClamp, float2(cosnh1, roughness)).y, 10.0);
        float coseh1 = dot(H1, V);
        float Ff1 = term2(coseh1, 0.02777778);
        float spec1 = bumpDot1 * rho_s * max(pH1 * Ff1 / dot(h1, h1), 0.0);
        finalLight += gSpecularAmount.x * light1 * spec1;
    }

    float3 outColor = finalLight * PI;
    if (pin.TextureCoordinate.y < -0.05)
    {
        outColor = 0;
    }
    return float4(max(float3(0, 0, 0), outColor), 1.0);
}
