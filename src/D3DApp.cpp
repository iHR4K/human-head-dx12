#include "D3DApp.h"

#include <windowsx.h>

LRESULT CALLBACK D3DApp::MainWindowProc(HWND window, UINT message, WPARAM wordParameter, LPARAM longParameter)
{
    if (message == WM_NCCREATE)
    {
        auto* create = reinterpret_cast<CREATESTRUCT*>(longParameter);
        SetWindowLongPtr(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(create->lpCreateParams));
    }
    D3DApp* app = reinterpret_cast<D3DApp*>(GetWindowLongPtr(window, GWLP_USERDATA));
    if (!app)
    {
        return DefWindowProc(window, message, wordParameter, longParameter);
    }
    return app->MessageProc(window, message, wordParameter, longParameter);
}

D3DApp::D3DApp(HINSTANCE appInstance)
    : m_AppInstance(appInstance)
{
}

D3DApp::~D3DApp()
{
    FlushCommandQueue();
}

int D3DApp::Run()
{
    MSG message{};
    while (message.message != WM_QUIT)
    {
        if (PeekMessage(&message, nullptr, 0, 0, PM_REMOVE))
        {
            TranslateMessage(&message);
            DispatchMessage(&message);
        }
        else
        {
            Update();
            Draw();
        }
    }
    return int(message.wParam);
}

bool D3DApp::Initialize()
{
    if (!InitializeMainWindow())
    {
        return false;
    }
    if (!InitializeDirect3D())
    {
        return false;
    }

    OnResize();
    return true;
}

LRESULT D3DApp::MessageProc(HWND window, UINT message, WPARAM wordParameter, LPARAM longParameter)
{
    switch (message)
    {
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    case WM_KEYDOWN:
        if (wordParameter == VK_ESCAPE)
        {
            PostQuitMessage(0);
        }
        return 0;
    case WM_LBUTTONDOWN:
    case WM_MBUTTONDOWN:
    case WM_RBUTTONDOWN:
        OnMouseDown(wordParameter, GET_X_LPARAM(longParameter), GET_Y_LPARAM(longParameter));
        return 0;
    case WM_LBUTTONUP:
    case WM_MBUTTONUP:
    case WM_RBUTTONUP:
        OnMouseUp(wordParameter, GET_X_LPARAM(longParameter), GET_Y_LPARAM(longParameter));
        return 0;
    case WM_MOUSEMOVE:
        OnMouseMove(wordParameter, GET_X_LPARAM(longParameter), GET_Y_LPARAM(longParameter));
        return 0;
    }
    return DefWindowProc(window, message, wordParameter, longParameter);
}

void D3DApp::CreateRenderTargetViewAndDepthStencilViewHeaps()
{
    m_RenderTargetViewHeap = D3DUtil::CreateDescriptorHeap(m_Device.Get(), D3D12_DESCRIPTOR_HEAP_TYPE_RTV, kSwapChainBufferCount, false);
    m_DepthStencilViewHeap = D3DUtil::CreateDescriptorHeap(m_Device.Get(), D3D12_DESCRIPTOR_HEAP_TYPE_DSV, 1, false);
}

void D3DApp::OnMouseDown(WPARAM, int, int)
{
}

void D3DApp::OnMouseUp(WPARAM, int, int)
{
}

void D3DApp::OnMouseMove(WPARAM, int, int)
{
}

void D3DApp::OnResize()
{
    for (int i = 0; i < kSwapChainBufferCount; ++i)
    {
        Texture& buffer = m_SwapChainBuffers[i];
        ThrowIfFailed(m_SwapChain->GetBuffer(i, IID_PPV_ARGS(&buffer.Resource)));
        buffer.State = D3D12_RESOURCE_STATE_PRESENT;
        buffer.Format = m_BackBufferFormat;
        buffer.Width = m_ClientWidth;
        buffer.Height = m_ClientHeight;
        buffer.RenderTargetView = AllocateRenderTargetView();
        m_Device->CreateRenderTargetView(buffer.Resource.Get(), nullptr, RenderTargetViewCpu(buffer.RenderTargetView));
    }
    m_CurrentBackBuffer = 0;
}

bool D3DApp::InitializeMainWindow()
{
    WNDCLASSA windowClass{};
    windowClass.lpfnWndProc = &D3DApp::MainWindowProc;
    windowClass.hInstance = m_AppInstance;
    windowClass.lpszClassName = "D3DAppWindow";
    windowClass.hCursor = LoadCursor(nullptr, IDC_ARROW);
    RegisterClassA(&windowClass);

    DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    RECT rect{0, 0, LONG(m_ClientWidth), LONG(m_ClientHeight)};
    AdjustWindowRect(&rect, style, FALSE);
    m_MainWindow = CreateWindowA("D3DAppWindow", m_MainWindowCaption.c_str(), style | WS_VISIBLE, CW_USEDEFAULT, CW_USEDEFAULT,
                                 rect.right - rect.left, rect.bottom - rect.top, nullptr, nullptr, windowClass.hInstance, this);
    return m_MainWindow != nullptr;
}

bool D3DApp::InitializeDirect3D()
{
#ifndef NDEBUG
    ComPtr<ID3D12Debug> debugController;
    if (SUCCEEDED(D3D12GetDebugInterface(IID_PPV_ARGS(&debugController))))
    {
        debugController->EnableDebugLayer();
    }
#endif

    ThrowIfFailed(CreateDXGIFactory1(IID_PPV_ARGS(&m_Factory)));

    ComPtr<IDXGIAdapter1> best;
    SIZE_T bestMemory = 0;
    for (UINT i = 0;; ++i)
    {
        ComPtr<IDXGIAdapter1> adapter;
        if (m_Factory->EnumAdapters1(i, &adapter) == DXGI_ERROR_NOT_FOUND)
        {
            break;
        }
        DXGI_ADAPTER_DESC1 description;
        adapter->GetDesc1(&description);
        if (description.Flags & DXGI_ADAPTER_FLAG_SOFTWARE)
        {
            continue;
        }
        if (!best || description.DedicatedVideoMemory > bestMemory)
        {
            best = adapter;
            bestMemory = description.DedicatedVideoMemory;
        }
    }
    if (!best)
    {
        throw std::runtime_error("no hardware adapter");
    }

    ThrowIfFailed(D3D12CreateDevice(best.Get(), D3D_FEATURE_LEVEL_11_0, IID_PPV_ARGS(&m_Device)));
    ThrowIfFailed(m_Device->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&m_Fence)));
    m_FenceEvent = CreateEvent(nullptr, FALSE, FALSE, nullptr);

    m_RenderTargetViewIncrement = m_Device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);
    m_DepthStencilViewIncrement = m_Device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_DSV);
    m_ShaderResourceViewIncrement = m_Device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);

    CreateCommandObjects();
    CreateSwapChain();
    CreateRenderTargetViewAndDepthStencilViewHeaps();
    return true;
}

void D3DApp::CreateCommandObjects()
{
    D3D12_COMMAND_QUEUE_DESC queueDescription{};
    queueDescription.Type = D3D12_COMMAND_LIST_TYPE_DIRECT;
    ThrowIfFailed(m_Device->CreateCommandQueue(&queueDescription, IID_PPV_ARGS(&m_CommandQueue)));
    ThrowIfFailed(m_Device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&m_CommandAllocator)));
    ThrowIfFailed(m_Device->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, m_CommandAllocator.Get(), nullptr, IID_PPV_ARGS(&m_CommandList)));

    m_CommandList->Close();
}

void D3DApp::CreateSwapChain()
{
    DXGI_SWAP_CHAIN_DESC1 description{};
    description.Width = m_ClientWidth;
    description.Height = m_ClientHeight;
    description.Format = m_BackBufferFormat;
    description.SampleDesc.Count = 1;
    description.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    description.BufferCount = kSwapChainBufferCount;
    description.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
    ThrowIfFailed(m_Factory->CreateSwapChainForHwnd(m_CommandQueue.Get(), m_MainWindow, &description, nullptr, nullptr, &m_SwapChain));
    m_Factory->MakeWindowAssociation(m_MainWindow, DXGI_MWA_NO_ALT_ENTER);
}

void D3DApp::FlushCommandQueue()
{
    if (!m_CommandQueue)
    {
        return;
    }
    ++m_CurrentFence;
    if (FAILED(m_CommandQueue->Signal(m_Fence.Get(), m_CurrentFence)))
    {
        return;
    }
    if (m_Fence->GetCompletedValue() < m_CurrentFence)
    {
        if (FAILED(m_Fence->SetEventOnCompletion(m_CurrentFence, m_FenceEvent)))
        {
            return;
        }
        WaitForSingleObject(m_FenceEvent, INFINITE);
    }
}

Texture& D3DApp::CurrentBackBuffer()
{
    return m_SwapChainBuffers[m_CurrentBackBuffer];
}

void D3DApp::Transition(Texture& texture, D3D12_RESOURCE_STATES state)
{
    if (texture.State == state)
    {
        return;
    }
    D3D12_RESOURCE_BARRIER barrier{};
    barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    barrier.Transition.pResource = texture.Resource.Get();
    barrier.Transition.StateBefore = texture.State;
    barrier.Transition.StateAfter = state;
    barrier.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
    m_CommandList->ResourceBarrier(1, &barrier);
    texture.State = state;
}

int D3DApp::AllocateRenderTargetView()
{
    return m_RenderTargetViewCount++;
}

int D3DApp::AllocateDepthStencilView()
{
    return m_DepthStencilViewCount++;
}

D3D12_CPU_DESCRIPTOR_HANDLE D3DApp::RenderTargetViewCpu(int index) const
{
    D3D12_CPU_DESCRIPTOR_HANDLE handle = m_RenderTargetViewHeap->GetCPUDescriptorHandleForHeapStart();
    handle.ptr += SIZE_T(index) * m_RenderTargetViewIncrement;
    return handle;
}

D3D12_CPU_DESCRIPTOR_HANDLE D3DApp::DepthStencilViewCpu(int index) const
{
    D3D12_CPU_DESCRIPTOR_HANDLE handle = m_DepthStencilViewHeap->GetCPUDescriptorHandleForHeapStart();
    handle.ptr += SIZE_T(index) * m_DepthStencilViewIncrement;
    return handle;
}
