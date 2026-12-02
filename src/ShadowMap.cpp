#include "ShadowMap.h"

ShadowMap::ShadowMap(ID3D12Device* device, UINT width, UINT height)
    : Depth(D3DUtil::CreateDepthTexture(device, width, height))
    , m_Device(device)
{
}

UINT ShadowMap::Width() const
{
    return Depth.Width;
}

UINT ShadowMap::Height() const
{
    return Depth.Height;
}

D3D12_VIEWPORT ShadowMap::Viewport() const
{
    return D3D12_VIEWPORT{0.0f, 0.0f, float(Depth.Width), float(Depth.Height), 0.0f, 1.0f};
}

D3D12_RECT ShadowMap::ScissorRect() const
{
    return D3D12_RECT{0, 0, LONG(Depth.Width), LONG(Depth.Height)};
}

void ShadowMap::BuildDescriptors(int shaderResourceViewIndex, D3D12_CPU_DESCRIPTOR_HANDLE shaderResourceView, int depthStencilViewIndex,
                                 D3D12_CPU_DESCRIPTOR_HANDLE depthStencilView)
{
    Depth.ShaderResourceView = shaderResourceViewIndex;
    Depth.DepthStencilView = depthStencilViewIndex;
    D3DUtil::CreateDepthViews(m_Device, Depth, shaderResourceView, depthStencilView);
}
