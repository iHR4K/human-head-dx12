#pragma once
#include "D3DUtil.h"

class ShadowMap
{
public:
    ShadowMap(ID3D12Device* device, UINT width, UINT height);
    ShadowMap(const ShadowMap& other) = delete;
    ShadowMap& operator=(const ShadowMap& other) = delete;

    UINT Width() const;
    UINT Height() const;
    D3D12_VIEWPORT Viewport() const;
    D3D12_RECT ScissorRect() const;

    void BuildDescriptors(int shaderResourceViewIndex, D3D12_CPU_DESCRIPTOR_HANDLE shaderResourceView, int depthStencilViewIndex,
                          D3D12_CPU_DESCRIPTOR_HANDLE depthStencilView);

    Texture Depth;

private:
    ID3D12Device* m_Device = nullptr;
};
