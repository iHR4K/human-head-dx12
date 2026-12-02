#pragma once
#include "D3DUtil.h"

#include <cstring>

template <typename T>
class UploadBuffer
{
public:
    UploadBuffer(ID3D12Device* device, UINT elementCount, bool isConstantBuffer)
    {
        m_ElementByteSize = sizeof(T);
        if (isConstantBuffer)
        {
            m_ElementByteSize = D3DUtil::CalcConstantBufferByteSize(sizeof(T));
        }
        m_UploadBuffer = D3DUtil::CreateBuffer(device, UINT64(m_ElementByteSize) * elementCount, D3D12_HEAP_TYPE_UPLOAD, D3D12_RESOURCE_STATE_GENERIC_READ);
        ThrowIfFailed(m_UploadBuffer->Map(0, nullptr, reinterpret_cast<void**>(&m_MappedData)));
    }

    UploadBuffer(const UploadBuffer& other) = delete;
    UploadBuffer& operator=(const UploadBuffer& other) = delete;

    ~UploadBuffer()
    {
        if (m_UploadBuffer)
        {
            m_UploadBuffer->Unmap(0, nullptr);
        }
        m_MappedData = nullptr;
    }

    ID3D12Resource* Resource() const
    {
        return m_UploadBuffer.Get();
    }

    D3D12_GPU_VIRTUAL_ADDRESS ElementAddress(int elementIndex) const
    {
        return m_UploadBuffer->GetGPUVirtualAddress() + UINT64(elementIndex) * m_ElementByteSize;
    }

    void CopyData(int elementIndex, const T& data)
    {
        std::memcpy(&m_MappedData[size_t(elementIndex) * m_ElementByteSize], &data, sizeof(T));
    }

private:
    ComPtr<ID3D12Resource> m_UploadBuffer;
    BYTE* m_MappedData = nullptr;
    UINT m_ElementByteSize = 0;
};
