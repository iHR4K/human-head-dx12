#pragma once
#include "D3DUtil.h"

class D3DApp
{
public:
    D3DApp(const D3DApp& other) = delete;
    D3DApp& operator=(const D3DApp& other) = delete;
    virtual ~D3DApp();

    int Run();

    virtual bool Initialize();
    virtual LRESULT MessageProc(HWND window, UINT message, WPARAM wordParameter, LPARAM longParameter);

protected:
    D3DApp(HINSTANCE appInstance);

    virtual void CreateRenderTargetViewAndDepthStencilViewHeaps();
    virtual void OnResize();
    virtual void Update() = 0;
    virtual void Draw() = 0;

    virtual void OnMouseDown(WPARAM buttonState, int x, int y);
    virtual void OnMouseUp(WPARAM buttonState, int x, int y);
    virtual void OnMouseMove(WPARAM buttonState, int x, int y);

    bool InitializeMainWindow();
    bool InitializeDirect3D();
    void CreateCommandObjects();
    void CreateSwapChain();

    void FlushCommandQueue();

    Texture& CurrentBackBuffer();
    void Transition(Texture& texture, D3D12_RESOURCE_STATES state);

    int AllocateRenderTargetView();
    int AllocateDepthStencilView();
    D3D12_CPU_DESCRIPTOR_HANDLE RenderTargetViewCpu(int index) const;
    D3D12_CPU_DESCRIPTOR_HANDLE DepthStencilViewCpu(int index) const;

    static constexpr int kSwapChainBufferCount = 2;

    std::string m_MainWindowCaption = "d3d App";
    UINT m_ClientWidth = 800;
    UINT m_ClientHeight = 600;
    DXGI_FORMAT m_BackBufferFormat = DXGI_FORMAT_R8G8B8A8_UNORM;

    HINSTANCE m_AppInstance = nullptr;
    HWND m_MainWindow = nullptr;

    ComPtr<IDXGIFactory4> m_Factory;
    ComPtr<IDXGISwapChain1> m_SwapChain;
    ComPtr<ID3D12Device> m_Device;

    ComPtr<ID3D12Fence> m_Fence;
    HANDLE m_FenceEvent = nullptr;
    UINT64 m_CurrentFence = 0;

    ComPtr<ID3D12CommandQueue> m_CommandQueue;
    ComPtr<ID3D12CommandAllocator> m_CommandAllocator;
    ComPtr<ID3D12GraphicsCommandList> m_CommandList;

    Texture m_SwapChainBuffers[kSwapChainBufferCount];
    int m_CurrentBackBuffer = 0;

    ComPtr<ID3D12DescriptorHeap> m_RenderTargetViewHeap;
    ComPtr<ID3D12DescriptorHeap> m_DepthStencilViewHeap;
    UINT m_RenderTargetViewIncrement = 0;
    UINT m_DepthStencilViewIncrement = 0;
    UINT m_ShaderResourceViewIncrement = 0;
    int m_RenderTargetViewCount = 0;
    int m_DepthStencilViewCount = 0;

private:
    static LRESULT CALLBACK MainWindowProc(HWND window, UINT message, WPARAM wordParameter, LPARAM longParameter);
};
