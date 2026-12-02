cbuffer cbPerObject : register(b0)
{
    float4x4 gWorld;
};

cbuffer cbPass : register(b1)
{
    float4x4 gViewProjection;
    float4x4 gShadowTransform0;
    float4x4 gShadowTransform1;
    float4 gLightPosition0;
    float4 gLightPosition1;
    float4 gEyePosition;
    float4 gSkyScale;
    float4 gPassScale;
    float4 gOutputGamma;
};

cbuffer cbMaterial : register(b2)
{
    float4 gDiffuseMix;
    float4 gDiffuseBrightness;
    float4 gDiffuseTweak;
    float4 gAlbedoGamma;
    float4 gAlbedoLerp;
    float4 gSpecularAmount;
    float4 gSpecularColor;
    float4 gGaussWeight[6];
};

Texture2D        gAlbedoTexture   : register(t0);
Texture2D        gSpecularTexture : register(t1);
Texture2D        gNormalTexture   : register(t2);
Texture2D<float> gShadowTexture0  : register(t3);
Texture2D<float> gShadowTexture1  : register(t4);
Texture2D        gBlurTexture0    : register(t5);
Texture2D        gBlurTexture1    : register(t6);
Texture2D        gBlurTexture2    : register(t7);
Texture2D        gBlurTexture3    : register(t8);
Texture2D        gBlurTexture4    : register(t9);
Texture2D        gRhoDTexture     : register(t10);
#ifdef SHADER_tonemapCube
TextureCube      gInputTexture    : register(t11);
#else
Texture2D        gInputTexture    : register(t11);
#endif
Texture2D        gStretchTexture  : register(t12);
Texture2D        gBloomTexture1   : register(t13);
Texture2D        gBloomTexture2   : register(t14);

SamplerState           gsamLinearClamp : register(s0);
SamplerComparisonState gsamShadow      : register(s1);

static const float PI = 3.141592653589793238;

struct VertexIn
{
    float3 Position          : POSITION;
    float3 Normal            : NORMAL;
    float2 TextureCoordinate : TEXCOORD0;
};

float3 vecMul(float4x4 m, float3 v)
{
    return float3(dot(m._11_12_13, v), dot(m._21_22_23, v), dot(m._31_32_33, v));
}

float shadow4(Texture2D<float> shadowMap, float4 coordinates, float bias)
{
    float3 p = float3(coordinates.xy, coordinates.z + bias) / coordinates.w;
    return shadowMap.SampleCmpLevelZero(gsamShadow, p.xy, p.z);
}

float term2(float coseh, float F0)
{
    coseh = 1.0 - coseh;
    coseh = pow(coseh, 5.0);
    return coseh + (1.0 - coseh) * F0;
}

static const float gBlurKernel[7] = { 0.006, 0.061, 0.242, 0.383, 0.242, 0.061, 0.006 };

float4 blur7(Texture2D image, float2 textureCoordinate, float2 step)
{
    float2 coordinate = textureCoordinate - step * 3.0;
    float4 sum = 0;
    [unroll]
    for (int i = 0; i < 7; ++i)
    {
        sum += gBlurKernel[i] * image.Sample(gsamLinearClamp, coordinate);
        coordinate += step;
    }
    return sum;
}
