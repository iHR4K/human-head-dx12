#include "D3DUtil.h"

#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>

static std::string DescribeFailure(HRESULT result, const char* call, const char* file, int lineNumber)
{
    char text[512];
    std::snprintf(text, sizeof text, "%s failed (hr=0x%08lx) at %s:%d", call, static_cast<unsigned long>(result), file, lineNumber);
    return text;
}

DxException::DxException(HRESULT result, const char* call, const char* file, int lineNumber)
    : std::runtime_error(DescribeFailure(result, call, file, lineNumber))
    , ErrorCode(result)
{
}

std::string D3DUtil::ReadText(const std::string& path)
{
    std::ifstream file(path, std::ios::binary);
    if (!file)
    {
        throw std::runtime_error("cannot open " + path);
    }
    return std::string((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
}

ComPtr<ID3DBlob> D3DUtil::CompileShader(const std::string& source, const std::string& name, const char* entryPoint, const char* target)
{
    ComPtr<ID3DBlob> code;
    ComPtr<ID3DBlob> errors;
    HRESULT result = D3DCompile(source.data(), source.size(), name.c_str(), nullptr, nullptr, entryPoint, target,
                                D3DCOMPILE_ENABLE_STRICTNESS | D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &code, &errors);
    if (FAILED(result))
    {
        const char* message = errors ? static_cast<const char*>(errors->GetBufferPointer()) : "?";
        throw std::runtime_error("HLSL " + name + " (" + entryPoint + "):\n" + message);
    }
    return code;
}

ComPtr<ID3D12Resource> D3DUtil::CreateBuffer(ID3D12Device* device, UINT64 byteSize, D3D12_HEAP_TYPE heapType, D3D12_RESOURCE_STATES state)
{
    D3D12_HEAP_PROPERTIES heap{};
    heap.Type = heapType;
    D3D12_RESOURCE_DESC description{};
    description.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    description.Width = byteSize;
    description.Height = 1;
    description.DepthOrArraySize = 1;
    description.MipLevels = 1;
    description.SampleDesc.Count = 1;
    description.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
    ComPtr<ID3D12Resource> buffer;
    ThrowIfFailed(device->CreateCommittedResource(&heap, D3D12_HEAP_FLAG_NONE, &description, state, nullptr, IID_PPV_ARGS(&buffer)));
    return buffer;
}

ComPtr<ID3D12Resource> D3DUtil::CreateDefaultBuffer(ID3D12Device* device, ID3D12GraphicsCommandList* commandList, const void* data, UINT64 byteSize,
                                                    ComPtr<ID3D12Resource>& uploadBuffer)
{
    ComPtr<ID3D12Resource> buffer = CreateBuffer(device, byteSize, D3D12_HEAP_TYPE_DEFAULT, D3D12_RESOURCE_STATE_COMMON);
    uploadBuffer = CreateBuffer(device, byteSize, D3D12_HEAP_TYPE_UPLOAD, D3D12_RESOURCE_STATE_GENERIC_READ);

    void* mapped = nullptr;
    ThrowIfFailed(uploadBuffer->Map(0, nullptr, &mapped));
    std::memcpy(mapped, data, size_t(byteSize));
    uploadBuffer->Unmap(0, nullptr);

    D3D12_RESOURCE_BARRIER barrier{};
    barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    barrier.Transition.pResource = buffer.Get();
    barrier.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;

    barrier.Transition.StateBefore = D3D12_RESOURCE_STATE_COMMON;
    barrier.Transition.StateAfter = D3D12_RESOURCE_STATE_COPY_DEST;
    commandList->ResourceBarrier(1, &barrier);

    commandList->CopyBufferRegion(buffer.Get(), 0, uploadBuffer.Get(), 0, byteSize);

    barrier.Transition.StateBefore = D3D12_RESOURCE_STATE_COPY_DEST;
    barrier.Transition.StateAfter = D3D12_RESOURCE_STATE_GENERIC_READ;
    commandList->ResourceBarrier(1, &barrier);
    return buffer;
}

ComPtr<ID3D12DescriptorHeap> D3DUtil::CreateDescriptorHeap(ID3D12Device* device, D3D12_DESCRIPTOR_HEAP_TYPE type, UINT count, bool shaderVisible)
{
    D3D12_DESCRIPTOR_HEAP_DESC description{};
    description.Type = type;
    description.NumDescriptors = count;
    description.Flags = shaderVisible ? D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE : D3D12_DESCRIPTOR_HEAP_FLAG_NONE;
    ComPtr<ID3D12DescriptorHeap> heap;
    ThrowIfFailed(device->CreateDescriptorHeap(&description, IID_PPV_ARGS(&heap)));
    return heap;
}

D3D12_RESOURCE_DESC D3DUtil::Texture2DDescription(UINT width, UINT height, UINT mipLevels, UINT arraySize, DXGI_FORMAT format, D3D12_RESOURCE_FLAGS flags)
{
    D3D12_RESOURCE_DESC description{};
    description.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
    description.Width = width;
    description.Height = height;
    description.DepthOrArraySize = UINT16(arraySize);
    description.MipLevels = UINT16(mipLevels);
    description.Format = format;
    description.SampleDesc.Count = 1;
    description.Flags = flags;
    return description;
}

Texture D3DUtil::CreateDepthTexture(ID3D12Device* device, UINT width, UINT height)
{
    Texture texture;
    texture.Width = width;
    texture.Height = height;
    texture.Format = DXGI_FORMAT_R32_TYPELESS;

    D3D12_HEAP_PROPERTIES heap{};
    heap.Type = D3D12_HEAP_TYPE_DEFAULT;
    D3D12_CLEAR_VALUE clear{};
    clear.Format = DXGI_FORMAT_D32_FLOAT;
    clear.DepthStencil.Depth = 1.0f;
    D3D12_RESOURCE_DESC description = Texture2DDescription(width, height, 1, 1, texture.Format, D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL);
    ThrowIfFailed(device->CreateCommittedResource(&heap, D3D12_HEAP_FLAG_NONE, &description, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, &clear,
                                                  IID_PPV_ARGS(&texture.Resource)));
    texture.State = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
    return texture;
}

void D3DUtil::CreateDepthViews(ID3D12Device* device, const Texture& texture, D3D12_CPU_DESCRIPTOR_HANDLE shaderResourceView,
                               D3D12_CPU_DESCRIPTOR_HANDLE depthStencilView)
{
    D3D12_SHADER_RESOURCE_VIEW_DESC shaderView{};
    shaderView.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
    shaderView.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
    shaderView.Texture2D.MipLevels = 1;
    shaderView.Format = DXGI_FORMAT_R32_FLOAT;
    device->CreateShaderResourceView(texture.Resource.Get(), &shaderView, shaderResourceView);

    D3D12_DEPTH_STENCIL_VIEW_DESC depthView{};
    depthView.Format = DXGI_FORMAT_D32_FLOAT;
    depthView.ViewDimension = D3D12_DSV_DIMENSION_TEXTURE2D;
    device->CreateDepthStencilView(texture.Resource.Get(), &depthView, depthStencilView);
}
