#pragma once
#include <windows.h>
#include <d3d12.h>
#include <d3dcompiler.h>
#include <DirectXMath.h>
#include <dxgi1_4.h>
#include <wrl/client.h>

#include <cstdint>
#include <stdexcept>
#include <string>
#include <vector>

using Microsoft::WRL::ComPtr;

class DxException : public std::runtime_error
{
public:
    DxException(HRESULT result, const char* call, const char* file, int lineNumber);

    HRESULT ErrorCode;
};

#ifndef ThrowIfFailed
#define ThrowIfFailed(call) \
    do \
    { \
        HRESULT hr__ = (call); \
        if (FAILED(hr__)) \
        { \
            throw DxException(hr__, #call, __FILE__, __LINE__); \
        } \
    } while (false)
#endif

inline DirectX::XMFLOAT4X4 Identity4x4()
{
    return DirectX::XMFLOAT4X4(1.0f, 0.0f, 0.0f, 0.0f,
                               0.0f, 1.0f, 0.0f, 0.0f,
                               0.0f, 0.0f, 1.0f, 0.0f,
                               0.0f, 0.0f, 0.0f, 1.0f);
}

struct Texture
{
    ComPtr<ID3D12Resource> Resource;
    ComPtr<ID3D12Resource> UploadHeap;
    D3D12_RESOURCE_STATES State = D3D12_RESOURCE_STATE_COMMON;
    DXGI_FORMAT Format = DXGI_FORMAT_UNKNOWN;
    UINT Width = 0;
    UINT Height = 0;
    int ShaderResourceView = -1;
    int RenderTargetView = -1;
    int DepthStencilView = -1;
};

struct SubmeshGeometry
{
    UINT IndexCount = 0;
    UINT StartIndexLocation = 0;
    INT BaseVertexLocation = 0;
};

struct MeshGeometry
{
    ComPtr<ID3D12Resource> VertexBufferGpu;
    ComPtr<ID3D12Resource> IndexBufferGpu;
    ComPtr<ID3D12Resource> VertexBufferUploader;
    ComPtr<ID3D12Resource> IndexBufferUploader;

    UINT VertexByteStride = 0;
    UINT VertexBufferByteSize = 0;
    DXGI_FORMAT IndexFormat = DXGI_FORMAT_R32_UINT;
    UINT IndexBufferByteSize = 0;

    D3D12_VERTEX_BUFFER_VIEW VertexBufferView() const
    {
        D3D12_VERTEX_BUFFER_VIEW view;
        view.BufferLocation = VertexBufferGpu->GetGPUVirtualAddress();
        view.StrideInBytes = VertexByteStride;
        view.SizeInBytes = VertexBufferByteSize;
        return view;
    }

    D3D12_INDEX_BUFFER_VIEW IndexBufferView() const
    {
        D3D12_INDEX_BUFFER_VIEW view;
        view.BufferLocation = IndexBufferGpu->GetGPUVirtualAddress();
        view.Format = IndexFormat;
        view.SizeInBytes = IndexBufferByteSize;
        return view;
    }

    void DisposeUploaders()
    {
        VertexBufferUploader = nullptr;
        IndexBufferUploader = nullptr;
    }
};

class D3DUtil
{
public:
    static UINT CalcConstantBufferByteSize(UINT byteSize)
    {
        return (byteSize + 255) & ~255u;
    }

    static std::string ReadText(const std::string& path);

    static ComPtr<ID3DBlob> CompileShader(const std::string& source, const std::string& name, const char* entryPoint, const char* target);

    static ComPtr<ID3D12Resource> CreateBuffer(ID3D12Device* device, UINT64 byteSize, D3D12_HEAP_TYPE heapType, D3D12_RESOURCE_STATES state);

    static ComPtr<ID3D12Resource> CreateDefaultBuffer(ID3D12Device* device, ID3D12GraphicsCommandList* commandList, const void* data, UINT64 byteSize,
                                                      ComPtr<ID3D12Resource>& uploadBuffer);

    static ComPtr<ID3D12DescriptorHeap> CreateDescriptorHeap(ID3D12Device* device, D3D12_DESCRIPTOR_HEAP_TYPE type, UINT count, bool shaderVisible);

    static D3D12_RESOURCE_DESC Texture2DDescription(UINT width, UINT height, UINT mipLevels, UINT arraySize, DXGI_FORMAT format, D3D12_RESOURCE_FLAGS flags);

    static Texture CreateDepthTexture(ID3D12Device* device, UINT width, UINT height);
    static void CreateDepthViews(ID3D12Device* device, const Texture& texture, D3D12_CPU_DESCRIPTOR_HANDLE shaderResourceView,
                                 D3D12_CPU_DESCRIPTOR_HANDLE depthStencilView);
};
