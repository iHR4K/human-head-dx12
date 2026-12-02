#pragma once
#include "D3DUtil.h"
#include "UploadBuffer.h"

#include <memory>

constexpr int kLightCount = 2;
constexpr int kBlurLevels = 5;

constexpr int kFrameResourceCount = 3;

struct ObjectConstants
{
    DirectX::XMFLOAT4X4 World = Identity4x4();
};

struct PassConstants
{
    DirectX::XMFLOAT4X4 ViewProjection = Identity4x4();
    DirectX::XMFLOAT4X4 ShadowTransform[kLightCount] = {Identity4x4(), Identity4x4()};
    DirectX::XMFLOAT4 LightPosition[kLightCount] = {};
    DirectX::XMFLOAT4 EyePosition = {0.0f, 0.0f, 0.0f, 1.0f};
    DirectX::XMFLOAT4 SkyScale = {};
    DirectX::XMFLOAT4 PassScale = {};
    DirectX::XMFLOAT4 OutputGamma = {};
};

struct MaterialConstants
{
    DirectX::XMFLOAT4 DiffuseMix = {};
    DirectX::XMFLOAT4 DiffuseBrightness = {};
    DirectX::XMFLOAT4 DiffuseTweak = {};
    DirectX::XMFLOAT4 AlbedoGamma = {};
    DirectX::XMFLOAT4 AlbedoLerp = {};
    DirectX::XMFLOAT4 SpecularAmount = {};
    DirectX::XMFLOAT4 SpecularColor = {};
    DirectX::XMFLOAT4 GaussWeight[1 + kBlurLevels] = {};
};

static_assert(sizeof(ObjectConstants) % 16 == 0, "constant buffers must be a multiple of float4");
static_assert(sizeof(PassConstants) % 16 == 0, "constant buffers must be a multiple of float4");
static_assert(sizeof(MaterialConstants) % 16 == 0, "constant buffers must be a multiple of float4");

struct Vertex
{
    DirectX::XMFLOAT3 Position;
    DirectX::XMFLOAT3 Normal;
    DirectX::XMFLOAT2 TextureCoordinate;
};

struct FrameResource
{
    FrameResource(ID3D12Device* device, UINT passCount, UINT objectCount, UINT materialCount);
    FrameResource(const FrameResource& other) = delete;
    FrameResource& operator=(const FrameResource& other) = delete;

    ComPtr<ID3D12CommandAllocator> CommandAllocator;

    std::unique_ptr<UploadBuffer<PassConstants>> PassConstantBuffer;
    std::unique_ptr<UploadBuffer<ObjectConstants>> ObjectConstantBuffer;
    std::unique_ptr<UploadBuffer<MaterialConstants>> MaterialConstantBuffer;

    UINT64 Fence = 0;
};
