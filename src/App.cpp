#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <cstring>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "D3DApp.h"
#include "FrameResource.h"
#include "NvidiaAssets.h"
#include "ShadowMap.h"

using DirectX::XM_PI;
using DirectX::XMConvertToRadians;
using DirectX::XMFLOAT3;
using DirectX::XMFLOAT4;
using DirectX::XMFLOAT4X4;
using DirectX::XMLoadFloat3;
using DirectX::XMMATRIX;
using DirectX::XMMatrixIdentity;
using DirectX::XMMatrixInverse;
using DirectX::XMMatrixLookAtRH;
using DirectX::XMMatrixPerspectiveFovRH;
using DirectX::XMMatrixRotationX;
using DirectX::XMMatrixRotationY;
using DirectX::XMMatrixRotationZ;
using DirectX::XMMatrixScaling;
using DirectX::XMMatrixTranslation;
using DirectX::XMStoreFloat4x4;
using DirectX::XMVECTOR;
using DirectX::XMVectorSet;

constexpr DXGI_FORMAT kHdrFormat = DXGI_FORMAT_R16G16B16A16_FLOAT;
constexpr DXGI_FORMAT kDepthFormat = DXGI_FORMAT_D32_FLOAT;

enum Slot : int
{
    SlotAlbedo,
    SlotSpecular,
    SlotNormal,
    SlotShadow0,
    SlotShadow1,
    SlotBlur0,
    SlotBlur1,
    SlotBlur2,
    SlotBlur3,
    SlotBlur4,
    SlotRhoD,
    SlotInput,
    SlotStretch,
    SlotBloom1,
    SlotBloom2,
    kSlotCount
};

struct TextureBinding
{
    Slot TargetSlot;
    Texture* Source;
};

enum class Pipeline : int
{
    Background,
    ShadowMap,
    TextureSpaceLighting,
    Lashes,
    Skin,
    BlurX,
    BlurY,
    Bloom1,
    Bloom2,
    Composite,
    Count
};

constexpr int kPipelineCount = int(Pipeline::Count);

struct PipelineDescription
{
    const char* VertexShader;
    const char* PixelShader;
    bool DepthTest;
    DXGI_FORMAT ColorFormat;
    DXGI_FORMAT DepthFormat;
};

constexpr PipelineDescription kPipelineDescriptions[kPipelineCount] = {
    {"bkg", "tonemapCube", false, kHdrFormat, kDepthFormat},
    {"_white", nullptr, true, DXGI_FORMAT_UNKNOWN, kDepthFormat},
    {"textureSpaceLight", "textureSpaceLight", false, kHdrFormat, DXGI_FORMAT_UNKNOWN},
    {"lashes", "lashes", true, kHdrFormat, kDepthFormat},
    {"threeLayerSkin", "threeLayerSkin", true, kHdrFormat, kDepthFormat},
    {"quad", "blurX", false, kHdrFormat, DXGI_FORMAT_UNKNOWN},
    {"quad", "blurY", false, kHdrFormat, DXGI_FORMAT_UNKNOWN},
    {"quad", "bloom1", false, kHdrFormat, DXGI_FORMAT_UNKNOWN},
    {"quad", "bloom2", false, kHdrFormat, DXGI_FORMAT_UNKNOWN},
    {"quad", "finalComp1", false, DXGI_FORMAT_R8G8B8A8_UNORM, DXGI_FORMAT_UNKNOWN},
};

constexpr int kShadowPassIndex = 0;
constexpr int kTextureSpacePassIndex = kShadowPassIndex + kLightCount;
constexpr int kBlurPassIndex = kTextureSpacePassIndex + 1;
constexpr int kMainPassIndex = kBlurPassIndex + 2 * kBlurLevels;
constexpr int kBloomPassIndex = kMainPassIndex + 1;
constexpr int kBloomPassCount = 3;
constexpr int kCompositePassIndex = kBloomPassIndex + kBloomPassCount;
constexpr int kPassCount = kCompositePassIndex + 1;

constexpr int kObjectCount = 4;

constexpr int kMaxDrawsPerFrame = 32;
constexpr int kDescriptorsPerFrame = kMaxDrawsPerFrame * kSlotCount;

struct Camera
{
    XMFLOAT4X4 World;
    float FieldOfView = 0.0f;
    float Aspect = 1.0f;
    float NearPlane = 0.1f;
    float FarPlane = 1000.0f;

    XMMATRIX ViewProjection() const
    {
        XMMATRIX view = XMMatrixInverse(nullptr, DirectX::XMLoadFloat4x4(&World));
        return view * XMMatrixPerspectiveFovRH(FieldOfView, Aspect, NearPlane, FarPlane);
    }

    XMFLOAT3 Eye() const
    {
        return {World._41, World._42, World._43};
    }
};

struct LightRig
{
    XMFLOAT3 OrbitRotation;
    XMFLOAT3 Offset;
    float ShadowFieldOfView;
};

static XMMATRIX NodeMatrix(const XMFLOAT3& rotation, const XMFLOAT3& translation)
{
    return XMMatrixRotationX(rotation.x) * XMMatrixRotationY(rotation.y) * XMMatrixRotationZ(rotation.z)
         * XMMatrixTranslation(translation.x, translation.y, translation.z);
}

struct Material
{
    int MaterialConstantBufferIndex = -1;
    int NumFramesDirty = kFrameResourceCount;
    MaterialConstants Constants;
};

struct RenderItem
{
    XMFLOAT4X4 World = Identity4x4();
    int NumFramesDirty = kFrameResourceCount;
    int ObjectConstantBufferIndex = -1;
    const MeshGeometry* Geometry = nullptr;
    SubmeshGeometry Submesh;
};

class App : public D3DApp
{
public:
    App(HINSTANCE appInstance);
    App(const App& other) = delete;
    App& operator=(const App& other) = delete;
    ~App() override;

    bool Initialize() override;

private:
    void CreateRenderTargetViewAndDepthStencilViewHeaps() override;
    void Update() override;
    void Draw() override;

    void OnMouseDown(WPARAM buttonState, int x, int y) override;
    void OnMouseUp(WPARAM buttonState, int x, int y) override;
    void OnMouseMove(WPARAM buttonState, int x, int y) override;

    void BuildDescriptorHeaps();
    void LoadTextures();
    void BuildRenderTargets();
    void BuildRootSignature();
    void BuildShadersAndInputLayout();
    void BuildGeometry();
    void BuildMaterials();
    void BuildRenderItems();
    void BuildLightsAndCameras();
    void BuildFrameResources();
    void BuildPipelineStates();

    void UpdateCamera();
    void UpdateObjectConstantBuffers();
    void UpdateMaterialConstantBuffers();
    void UpdateShadowPassConstants();
    void UpdateTextureSpacePassConstants();
    void UpdateBlurPassConstants();
    void UpdateMainPassConstants();
    void UpdateBloomPassConstants();
    void UpdateCompositePassConstants();

    void DrawSceneToShadowMaps();
    void DrawTextureSpaceLighting();
    void DrawBlurCascade();
    void DrawHeadAndBackground();
    void DrawBloom();
    void DrawComposite();
    void DrawFullscreen(Pipeline pipeline, int passIndex, Texture& source, Texture& target);

    static constexpr const char* kModelsDirectory = "data/models/";
    static constexpr const char* kTexturesDirectory = "data/textures/";
    static constexpr const char* kShaderDirectory = "dx12/shaders/";

    static constexpr XMFLOAT3 kHeadCentre{-3.72258f, -16.0409f, 10.1545f};
    static constexpr float kHeadRadius = 168.349f;

    static constexpr UINT kShadowMapSize = 2048;
    static constexpr UINT kTextureSpaceSize = 2048;
    static constexpr UINT kHighResolutionWidth = 2500;
    static constexpr UINT kHighResolutionHeight = 1500;

    static constexpr float kBackgroundScale = 0.6f;

    static constexpr LightRig kLightRigs[kLightCount] = {
        {{-1.0f, 0.75f, 0.0f}, {-234.0f, 0.0f, 638.0f}, 0.44f},
        {{0.0f, -2.2f, 0.0f}, {-234.0f, 100.0f, 638.0f}, 0.45f},
    };

    static constexpr XMFLOAT3 kShadowCameraOffset{-234.0f, 0.0f, 638.0f};
    static constexpr float kShadowCameraYaw = -0.34906584f;
    static constexpr float kShadowNearPlane = 500.0f;
    static constexpr float kShadowFarPlane = 800.0f;

    static constexpr float kMainFieldOfView = 0.3f;
    static constexpr float kMainNearPlane = 10.0f;
    static constexpr float kMainFarPlane = 2000.0f;

    static constexpr float kBlurScale[kBlurLevels] = {2.0f, 3.387f, 5.60683f, 10.8565f, 21.1558f};
    static constexpr float kBloomScale[kBloomPassCount] = {0.0867309f, 0.0867309f, 0.223261f};

    void SetLights(PassConstants& pass) const;
    std::vector<TextureBinding> HeadTextureBindings();

    static XMMATRIX ShadowWindowMatrix();
    XMFLOAT4 EyePosition() const;

    void BindTargets(Texture* color, Texture* depth);
    void BindBackBuffer();
    void SetViewport(const D3D12_CPU_DESCRIPTOR_HANDLE* renderTargetView, const D3D12_CPU_DESCRIPTOR_HANDLE* depthStencilView, UINT width, UINT height);
    void SetPass(int passIndex);
    void SetPipeline(Pipeline pipeline);
    void BindTextures(const std::vector<TextureBinding>& bindings);
    void DrawRenderItem(const RenderItem& item);

    int AllocateShaderResourceView();
    D3D12_CPU_DESCRIPTOR_HANDLE ShaderResourceViewCpu(int index) const;
    void MakeNullShaderResourceViews();
    int NullShaderResourceViewFor(int slot) const;
    void UploadTexture(Texture& texture, const std::vector<NvidiaTextureLevel>& subresources, UINT mipLevels, UINT arraySize);
    Texture CreateFileTexture(const std::string& path);
    Texture CreateCube(DXGI_FORMAT format, UINT faceSize, UINT mipLevels, const std::vector<NvidiaTextureLevel>& subresources);
    Texture CreateEnvironmentCube(const std::string& path);
    Texture CreateColorTarget(UINT width, UINT height, DXGI_FORMAT format);
    Texture CreateDepthTarget(UINT width, UINT height);

    ComPtr<ID3DBlob> CompileShaderFile(const std::string& stem, bool vertexStage);
    static const NvidiaMesh& FindMesh(const std::vector<NvidiaMesh>& meshes, const std::string& name);
    static SubmeshGeometry AppendMesh(std::vector<Vertex>& vertices, std::vector<uint32_t>& indices, const std::vector<Vertex>& meshVertices,
                                      const std::vector<uint32_t>& meshIndices);
    static SubmeshGeometry AppendNvidiaMesh(std::vector<Vertex>& vertices, std::vector<uint32_t>& indices, const NvidiaMesh& mesh);
    static SubmeshGeometry AppendSkybox(std::vector<Vertex>& vertices, std::vector<uint32_t>& indices);

    std::vector<std::unique_ptr<FrameResource>> m_FrameResources;
    FrameResource* m_CurrentFrameResource = nullptr;
    int m_CurrentFrameResourceIndex = 0;
    int m_DescriptorCursor = 0;

    ComPtr<ID3D12RootSignature> m_RootSignature;
    ComPtr<ID3D12DescriptorHeap> m_ShaderResourceViewHeapCpu;
    ComPtr<ID3D12DescriptorHeap> m_ShaderResourceViewHeapGpu;
    int m_ShaderResourceViewCount = 0;
    int m_NullShaderResourceView2D = 0;
    int m_NullShaderResourceViewDepth = 0;

    std::map<std::string, ComPtr<ID3DBlob>> m_Shaders;
    std::vector<D3D12_INPUT_ELEMENT_DESC> m_InputLayout;
    ComPtr<ID3D12PipelineState> m_PipelineStates[kPipelineCount];

    Texture m_Albedo;
    Texture m_Specular;
    Texture m_Normal;
    Texture m_RhoD;
    Texture m_FaceStretch;
    Texture m_NightCube;

    std::unique_ptr<ShadowMap> m_ShadowMaps[kLightCount];
    Texture m_TextureSpaceLight;
    Texture m_Blur[kBlurLevels];
    Texture m_BlurTemporary[4];
    Texture m_HighResolutionColor;
    Texture m_HighResolutionDepth;
    Texture m_BloomTemporary[3];

    MeshGeometry m_Geometry;
    SubmeshGeometry m_HeadSubmesh;
    SubmeshGeometry m_LashesSubmesh;
    SubmeshGeometry m_QuadSubmesh;
    SubmeshGeometry m_SkyboxSubmesh;
    RenderItem m_HeadItem;
    RenderItem m_LashesItem;
    RenderItem m_QuadItem;
    RenderItem m_SkyboxItem;
    Material m_SkinMaterial;

    Camera m_MainCamera;
    Camera m_ShadowCamera[kLightCount];
    XMFLOAT4 m_LightPosition[kLightCount];

    float m_Theta = 0.5f * XM_PI;
    float m_Phi = 0.5f * XM_PI;
    float m_Radius = 0.0f;
    POINT m_LastMousePosition{};
};

App::App(HINSTANCE appInstance)
    : D3DApp(appInstance)
{
    m_MainWindowCaption = "NVIDIA Human Head - Direct3D 12";
    m_ClientWidth = 1280;
    m_ClientHeight = 768;
}

App::~App()
{
    FlushCommandQueue();
}

bool App::Initialize()
{
    if (!D3DApp::Initialize())
    {
        return false;
    }

    ThrowIfFailed(m_CommandList->Reset(m_CommandAllocator.Get(), nullptr));

    BuildDescriptorHeaps();
    LoadTextures();
    BuildRenderTargets();
    BuildRootSignature();
    BuildShadersAndInputLayout();
    BuildGeometry();
    BuildMaterials();
    BuildRenderItems();
    BuildLightsAndCameras();
    BuildFrameResources();
    BuildPipelineStates();

    ThrowIfFailed(m_CommandList->Close());
    ID3D12CommandList* commandLists[] = {m_CommandList.Get()};
    m_CommandQueue->ExecuteCommandLists(1, commandLists);
    FlushCommandQueue();

    for (Texture* texture : {&m_Albedo, &m_Specular, &m_Normal, &m_RhoD, &m_FaceStretch, &m_NightCube})
    {
        texture->UploadHeap.Reset();
    }
    m_Geometry.DisposeUploaders();
    return true;
}

void App::CreateRenderTargetViewAndDepthStencilViewHeaps()
{
    m_RenderTargetViewHeap = D3DUtil::CreateDescriptorHeap(m_Device.Get(), D3D12_DESCRIPTOR_HEAP_TYPE_RTV, 32, false);
    m_DepthStencilViewHeap = D3DUtil::CreateDescriptorHeap(m_Device.Get(), D3D12_DESCRIPTOR_HEAP_TYPE_DSV, 8, false);
}

void App::Update()
{
    UpdateCamera();

    m_CurrentFrameResourceIndex = (m_CurrentFrameResourceIndex + 1) % kFrameResourceCount;
    m_CurrentFrameResource = m_FrameResources[m_CurrentFrameResourceIndex].get();

    if (m_CurrentFrameResource->Fence != 0 && m_Fence->GetCompletedValue() < m_CurrentFrameResource->Fence)
    {
        ThrowIfFailed(m_Fence->SetEventOnCompletion(m_CurrentFrameResource->Fence, m_FenceEvent));
        WaitForSingleObject(m_FenceEvent, INFINITE);
    }

    UpdateObjectConstantBuffers();
    UpdateMaterialConstantBuffers();
    UpdateShadowPassConstants();
    UpdateTextureSpacePassConstants();
    UpdateBlurPassConstants();
    UpdateMainPassConstants();
    UpdateBloomPassConstants();
    UpdateCompositePassConstants();
}

void App::OnMouseDown(WPARAM, int x, int y)
{
    m_LastMousePosition.x = x;
    m_LastMousePosition.y = y;
    SetCapture(m_MainWindow);
}

void App::OnMouseUp(WPARAM, int, int)
{
    ReleaseCapture();
}

void App::OnMouseMove(WPARAM buttonState, int x, int y)
{
    if ((buttonState & MK_LBUTTON) != 0)
    {
        float dx = XMConvertToRadians(0.25f * static_cast<float>(x - m_LastMousePosition.x));
        float dy = XMConvertToRadians(0.25f * static_cast<float>(y - m_LastMousePosition.y));

        m_Theta += dx;
        m_Phi += dy;
        m_Phi = std::clamp(m_Phi, 0.1f, XM_PI - 0.1f);
    }

    m_LastMousePosition.x = x;
    m_LastMousePosition.y = y;
}

void App::UpdateCamera()
{
    float x = m_Radius * std::sin(m_Phi) * std::cos(m_Theta);
    float z = m_Radius * std::sin(m_Phi) * std::sin(m_Theta);
    float y = m_Radius * std::cos(m_Phi);

    XMVECTOR position = XMVectorSet(kHeadCentre.x + x, kHeadCentre.y + y, kHeadCentre.z + z, 1.0f);
    XMVECTOR target = XMLoadFloat3(&kHeadCentre);
    XMVECTOR up = XMVectorSet(0.0f, 1.0f, 0.0f, 0.0f);
    XMMATRIX view = XMMatrixLookAtRH(position, target, up);
    XMStoreFloat4x4(&m_MainCamera.World, XMMatrixInverse(nullptr, view));
}

void App::UpdateObjectConstantBuffers()
{
    UploadBuffer<ObjectConstants>& objectBuffer = *m_CurrentFrameResource->ObjectConstantBuffer;
    for (RenderItem* item : {&m_HeadItem, &m_LashesItem, &m_QuadItem, &m_SkyboxItem})
    {
        if (item->NumFramesDirty > 0)
        {
            ObjectConstants constants;
            constants.World = item->World;
            objectBuffer.CopyData(item->ObjectConstantBufferIndex, constants);
            --item->NumFramesDirty;
        }
    }
}

void App::UpdateMaterialConstantBuffers()
{
    if (m_SkinMaterial.NumFramesDirty > 0)
    {
        m_CurrentFrameResource->MaterialConstantBuffer->CopyData(m_SkinMaterial.MaterialConstantBufferIndex, m_SkinMaterial.Constants);
        --m_SkinMaterial.NumFramesDirty;
    }
}

void App::UpdateShadowPassConstants()
{
    for (int i = 0; i < kLightCount; ++i)
    {
        PassConstants pass;
        XMStoreFloat4x4(&pass.ViewProjection, m_ShadowCamera[i].ViewProjection());
        m_CurrentFrameResource->PassConstantBuffer->CopyData(kShadowPassIndex + i, pass);
    }
}

void App::UpdateTextureSpacePassConstants()
{
    PassConstants pass;
    SetLights(pass);
    m_CurrentFrameResource->PassConstantBuffer->CopyData(kTextureSpacePassIndex, pass);
}

void App::UpdateBlurPassConstants()
{
    for (int level = 0; level < kBlurLevels; ++level)
    {
        PassConstants pass;
        pass.PassScale = {kBlurScale[level], 0.0f, 0.0f, 0.0f};
        m_CurrentFrameResource->PassConstantBuffer->CopyData(kBlurPassIndex + 2 * level, pass);
        m_CurrentFrameResource->PassConstantBuffer->CopyData(kBlurPassIndex + 2 * level + 1, pass);
    }
}

void App::UpdateMainPassConstants()
{
    PassConstants pass;
    XMStoreFloat4x4(&pass.ViewProjection, m_MainCamera.ViewProjection());
    SetLights(pass);
    pass.SkyScale = {kBackgroundScale, 0.0f, 0.0f, 0.0f};
    m_CurrentFrameResource->PassConstantBuffer->CopyData(kMainPassIndex, pass);
}

void App::UpdateBloomPassConstants()
{
    for (int step = 0; step < kBloomPassCount; ++step)
    {
        PassConstants pass;
        pass.PassScale = {kBloomScale[step], 0.0f, 0.0f, 0.0f};
        m_CurrentFrameResource->PassConstantBuffer->CopyData(kBloomPassIndex + step, pass);
    }
}

void App::UpdateCompositePassConstants()
{
    PassConstants pass;
    pass.OutputGamma = {0.365f, 0.0f, 0.0f, 0.0f};
    pass.PassScale = {0.220873f, 0.0f, 0.0f, 0.0f};
    m_CurrentFrameResource->PassConstantBuffer->CopyData(kCompositePassIndex, pass);
}

void App::SetLights(PassConstants& pass) const
{
    for (int i = 0; i < kLightCount; ++i)
    {
        pass.LightPosition[i] = m_LightPosition[i];
        XMStoreFloat4x4(&pass.ShadowTransform[i], m_ShadowCamera[i].ViewProjection() * ShadowWindowMatrix());
    }
    pass.EyePosition = EyePosition();
}

XMMATRIX App::ShadowWindowMatrix()
{
    return XMMatrixScaling(0.5f, -0.5f, 1.0f) * XMMatrixTranslation(0.5f, 0.5f, 0.0f);
}

XMFLOAT4 App::EyePosition() const
{
    XMFLOAT3 eye = m_MainCamera.Eye();
    return {eye.x, eye.y, eye.z, 1.0f};
}

void App::Draw()
{
    ID3D12CommandAllocator* allocator = m_CurrentFrameResource->CommandAllocator.Get();
    ThrowIfFailed(allocator->Reset());
    ThrowIfFailed(m_CommandList->Reset(allocator, nullptr));

    ID3D12DescriptorHeap* heaps[] = {m_ShaderResourceViewHeapGpu.Get()};
    m_CommandList->SetDescriptorHeaps(1, heaps);
    m_CommandList->SetGraphicsRootSignature(m_RootSignature.Get());
    m_CommandList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

    D3D12_VERTEX_BUFFER_VIEW vertexBufferView = m_Geometry.VertexBufferView();
    D3D12_INDEX_BUFFER_VIEW indexBufferView = m_Geometry.IndexBufferView();
    m_CommandList->IASetVertexBuffers(0, 1, &vertexBufferView);
    m_CommandList->IASetIndexBuffer(&indexBufferView);
    m_CommandList->SetGraphicsRootConstantBufferView(2, m_CurrentFrameResource->MaterialConstantBuffer->ElementAddress(m_SkinMaterial.MaterialConstantBufferIndex));
    m_DescriptorCursor = m_CurrentFrameResourceIndex * kDescriptorsPerFrame;

    DrawSceneToShadowMaps();
    DrawTextureSpaceLighting();
    DrawBlurCascade();
    DrawHeadAndBackground();
    DrawBloom();
    DrawComposite();

    Transition(CurrentBackBuffer(), D3D12_RESOURCE_STATE_PRESENT);
    ThrowIfFailed(m_CommandList->Close());
    ID3D12CommandList* commandLists[] = {m_CommandList.Get()};
    m_CommandQueue->ExecuteCommandLists(1, commandLists);

    ThrowIfFailed(m_SwapChain->Present(1, 0));
    m_CurrentBackBuffer = (m_CurrentBackBuffer + 1) % kSwapChainBufferCount;

    m_CurrentFrameResource->Fence = ++m_CurrentFence;
    m_CommandQueue->Signal(m_Fence.Get(), m_CurrentFence);
}

void App::DrawSceneToShadowMaps()
{
    for (int i = 0; i < kLightCount; ++i)
    {
        ShadowMap& shadowMap = *m_ShadowMaps[i];
        D3D12_VIEWPORT viewport = shadowMap.Viewport();
        D3D12_RECT scissorRect = shadowMap.ScissorRect();
        m_CommandList->RSSetViewports(1, &viewport);
        m_CommandList->RSSetScissorRects(1, &scissorRect);

        Transition(shadowMap.Depth, D3D12_RESOURCE_STATE_DEPTH_WRITE);
        D3D12_CPU_DESCRIPTOR_HANDLE depthStencilView = DepthStencilViewCpu(shadowMap.Depth.DepthStencilView);
        m_CommandList->ClearDepthStencilView(depthStencilView, D3D12_CLEAR_FLAG_DEPTH, 1.0f, 0, 0, nullptr);
        m_CommandList->OMSetRenderTargets(0, nullptr, FALSE, &depthStencilView);

        SetPass(kShadowPassIndex + i);
        SetPipeline(Pipeline::ShadowMap);
        BindTextures({});
        DrawRenderItem(m_HeadItem);
    }
}

void App::DrawTextureSpaceLighting()
{
    BindTargets(&m_TextureSpaceLight, nullptr);
    SetPass(kTextureSpacePassIndex);
    SetPipeline(Pipeline::TextureSpaceLighting);
    BindTextures(HeadTextureBindings());
    DrawRenderItem(m_HeadItem);
}

void App::DrawBlurCascade()
{
    Texture* sources[kBlurLevels] = {&m_TextureSpaceLight, &m_Blur[0], &m_Blur[1], &m_Blur[2], &m_Blur[3]};
    Texture* temporaries[kBlurLevels] = {&m_BlurTemporary[0], &m_BlurTemporary[1], &m_BlurTemporary[2], &m_BlurTemporary[2], &m_BlurTemporary[3]};
    for (int level = 0; level < kBlurLevels; ++level)
    {
        DrawFullscreen(Pipeline::BlurX, kBlurPassIndex + 2 * level, *sources[level], *temporaries[level]);
        DrawFullscreen(Pipeline::BlurY, kBlurPassIndex + 2 * level + 1, *temporaries[level], m_Blur[level]);
    }
}

void App::DrawHeadAndBackground()
{
    BindTargets(&m_HighResolutionColor, &m_HighResolutionDepth);
    SetPass(kMainPassIndex);

    SetPipeline(Pipeline::Background);
    BindTextures({{SlotInput, &m_NightCube}});
    DrawRenderItem(m_SkyboxItem);

    SetPipeline(Pipeline::Lashes);
    BindTextures({});
    DrawRenderItem(m_LashesItem);

    SetPipeline(Pipeline::Skin);
    std::vector<TextureBinding> bindings = HeadTextureBindings();
    for (int level = 0; level < kBlurLevels; ++level)
    {
        bindings.push_back({Slot(SlotBlur0 + level), &m_Blur[level]});
    }
    BindTextures(bindings);
    DrawRenderItem(m_HeadItem);
}

void App::DrawBloom()
{
    DrawFullscreen(Pipeline::Bloom1, kBloomPassIndex, m_HighResolutionColor, m_BloomTemporary[0]);
    DrawFullscreen(Pipeline::Bloom2, kBloomPassIndex + 1, m_BloomTemporary[0], m_BloomTemporary[1]);
    DrawFullscreen(Pipeline::Bloom1, kBloomPassIndex + 2, m_BloomTemporary[1], m_BloomTemporary[2]);
}

void App::DrawComposite()
{
    BindBackBuffer();
    SetPass(kCompositePassIndex);
    SetPipeline(Pipeline::Composite);
    BindTextures({{SlotInput, &m_HighResolutionColor}, {SlotBloom1, &m_BloomTemporary[1]}, {SlotBloom2, &m_BloomTemporary[2]}});
    DrawRenderItem(m_QuadItem);
}

void App::DrawFullscreen(Pipeline pipeline, int passIndex, Texture& source, Texture& target)
{
    BindTargets(&target, nullptr);
    SetPass(passIndex);
    SetPipeline(pipeline);
    BindTextures({{SlotInput, &source}, {SlotStretch, &m_FaceStretch}});
    DrawRenderItem(m_QuadItem);
}

std::vector<TextureBinding> App::HeadTextureBindings()
{
    return {{SlotAlbedo, &m_Albedo},
            {SlotSpecular, &m_Specular},
            {SlotNormal, &m_Normal},
            {SlotShadow0, &m_ShadowMaps[0]->Depth},
            {SlotShadow1, &m_ShadowMaps[1]->Depth},
            {SlotRhoD, &m_RhoD}};
}

void App::BindTargets(Texture* color, Texture* depth)
{
    D3D12_CPU_DESCRIPTOR_HANDLE renderTargetView{};
    D3D12_CPU_DESCRIPTOR_HANDLE depthStencilView{};
    UINT width = 0;
    UINT height = 0;
    if (color)
    {
        Transition(*color, D3D12_RESOURCE_STATE_RENDER_TARGET);
        renderTargetView = RenderTargetViewCpu(color->RenderTargetView);
        width = color->Width;
        height = color->Height;
    }
    if (depth)
    {
        Transition(*depth, D3D12_RESOURCE_STATE_DEPTH_WRITE);
        depthStencilView = DepthStencilViewCpu(depth->DepthStencilView);
        width = depth->Width;
        height = depth->Height;
    }
    SetViewport(color ? &renderTargetView : nullptr, depth ? &depthStencilView : nullptr, width, height);
}

void App::BindBackBuffer()
{
    Texture& backBuffer = CurrentBackBuffer();
    Transition(backBuffer, D3D12_RESOURCE_STATE_RENDER_TARGET);
    D3D12_CPU_DESCRIPTOR_HANDLE renderTargetView = RenderTargetViewCpu(backBuffer.RenderTargetView);
    SetViewport(&renderTargetView, nullptr, backBuffer.Width, backBuffer.Height);
}

void App::SetViewport(const D3D12_CPU_DESCRIPTOR_HANDLE* renderTargetView, const D3D12_CPU_DESCRIPTOR_HANDLE* depthStencilView, UINT width, UINT height)
{
    m_CommandList->OMSetRenderTargets(renderTargetView ? 1 : 0, renderTargetView, FALSE, depthStencilView);
    D3D12_VIEWPORT viewport{0, 0, float(width), float(height), 0, 1};
    D3D12_RECT scissorRect{0, 0, LONG(width), LONG(height)};
    m_CommandList->RSSetViewports(1, &viewport);
    m_CommandList->RSSetScissorRects(1, &scissorRect);
    if (renderTargetView)
    {
        const float clearColor[4] = {0, 0, 0, 0};
        m_CommandList->ClearRenderTargetView(*renderTargetView, clearColor, 0, nullptr);
    }
    if (depthStencilView)
    {
        m_CommandList->ClearDepthStencilView(*depthStencilView, D3D12_CLEAR_FLAG_DEPTH, 1.0f, 0, 0, nullptr);
    }
}

void App::SetPass(int passIndex)
{
    m_CommandList->SetGraphicsRootConstantBufferView(1, m_CurrentFrameResource->PassConstantBuffer->ElementAddress(passIndex));
}

void App::SetPipeline(Pipeline pipeline)
{
    m_CommandList->SetPipelineState(m_PipelineStates[int(pipeline)].Get());
}

void App::BindTextures(const std::vector<TextureBinding>& bindings)
{
    Texture* textures[kSlotCount] = {};
    for (const TextureBinding& binding : bindings)
    {
        textures[binding.TargetSlot] = binding.Source;
    }

    D3D12_GPU_DESCRIPTOR_HANDLE gpuBase = m_ShaderResourceViewHeapGpu->GetGPUDescriptorHandleForHeapStart();
    gpuBase.ptr += UINT64(m_DescriptorCursor) * m_ShaderResourceViewIncrement;
    D3D12_CPU_DESCRIPTOR_HANDLE cpuBase = m_ShaderResourceViewHeapGpu->GetCPUDescriptorHandleForHeapStart();
    cpuBase.ptr += SIZE_T(m_DescriptorCursor) * m_ShaderResourceViewIncrement;
    for (int slot = 0; slot < kSlotCount; ++slot)
    {
        int shaderResourceView = NullShaderResourceViewFor(slot);
        if (Texture* texture = textures[slot])
        {
            bool readable = texture->State == D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE || texture->State == D3D12_RESOURCE_STATE_COMMON;
            if (!readable)
            {
                Transition(*texture, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
            }
            shaderResourceView = texture->ShaderResourceView;
        }
        D3D12_CPU_DESCRIPTOR_HANDLE destination = cpuBase;
        destination.ptr += SIZE_T(slot) * m_ShaderResourceViewIncrement;
        m_Device->CopyDescriptorsSimple(1, destination, ShaderResourceViewCpu(shaderResourceView), D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
    }
    m_DescriptorCursor += kSlotCount;
    m_CommandList->SetGraphicsRootDescriptorTable(3, gpuBase);
}

void App::DrawRenderItem(const RenderItem& item)
{
    m_CommandList->SetGraphicsRootConstantBufferView(0, m_CurrentFrameResource->ObjectConstantBuffer->ElementAddress(item.ObjectConstantBufferIndex));
    m_CommandList->DrawIndexedInstanced(item.Submesh.IndexCount, 1, item.Submesh.StartIndexLocation, item.Submesh.BaseVertexLocation, 0);
}

int App::AllocateShaderResourceView()
{
    return m_ShaderResourceViewCount++;
}

D3D12_CPU_DESCRIPTOR_HANDLE App::ShaderResourceViewCpu(int index) const
{
    D3D12_CPU_DESCRIPTOR_HANDLE handle = m_ShaderResourceViewHeapCpu->GetCPUDescriptorHandleForHeapStart();
    handle.ptr += SIZE_T(index) * m_ShaderResourceViewIncrement;
    return handle;
}

void App::BuildDescriptorHeaps()
{
    m_ShaderResourceViewHeapCpu = D3DUtil::CreateDescriptorHeap(m_Device.Get(), D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV, 128, false);
    m_ShaderResourceViewHeapGpu = D3DUtil::CreateDescriptorHeap(m_Device.Get(), D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV, kFrameResourceCount * kDescriptorsPerFrame, true);
    MakeNullShaderResourceViews();
}

void App::MakeNullShaderResourceViews()
{
    D3D12_SHADER_RESOURCE_VIEW_DESC description{};
    description.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
    description.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
    description.Texture2D.MipLevels = 1;

    description.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    m_NullShaderResourceView2D = AllocateShaderResourceView();
    m_Device->CreateShaderResourceView(nullptr, &description, ShaderResourceViewCpu(m_NullShaderResourceView2D));

    description.Format = DXGI_FORMAT_R32_FLOAT;
    m_NullShaderResourceViewDepth = AllocateShaderResourceView();
    m_Device->CreateShaderResourceView(nullptr, &description, ShaderResourceViewCpu(m_NullShaderResourceViewDepth));
}

int App::NullShaderResourceViewFor(int slot) const
{
    bool isShadowMap = slot == SlotShadow0 || slot == SlotShadow1;
    return isShadowMap ? m_NullShaderResourceViewDepth : m_NullShaderResourceView2D;
}

void App::LoadTextures()
{
    const std::string textures = kTexturesDirectory;
    m_Albedo = CreateFileTexture(textures + "AdrianAlbedo.tga");
    m_Specular = CreateFileTexture(textures + "AdrianSpec.tga");
    m_Normal = CreateFileTexture(textures + "AdrianFinalNormal.tga");
    m_RhoD = CreateFileTexture(textures + "rho_d.tga");
    m_FaceStretch = CreateFileTexture(textures + "FaceStretchXY.tga");
    m_NightCube = CreateEnvironmentCube(textures + "cube_diaCourt.exr");
}

void App::BuildRenderTargets()
{
    for (std::unique_ptr<ShadowMap>& shadowMap : m_ShadowMaps)
    {
        shadowMap = std::make_unique<ShadowMap>(m_Device.Get(), kShadowMapSize, kShadowMapSize);
        int shaderResourceView = AllocateShaderResourceView();
        int depthStencilView = AllocateDepthStencilView();
        shadowMap->BuildDescriptors(shaderResourceView, ShaderResourceViewCpu(shaderResourceView), depthStencilView, DepthStencilViewCpu(depthStencilView));
    }
    m_TextureSpaceLight = CreateColorTarget(kTextureSpaceSize, kTextureSpaceSize, kHdrFormat);

    const UINT blurSizes[kBlurLevels] = {2048, 1024, 1024, 1024, 512};
    for (int level = 0; level < kBlurLevels; ++level)
    {
        m_Blur[level] = CreateColorTarget(blurSizes[level], blurSizes[level], kHdrFormat);
    }
    m_BlurTemporary[0] = CreateColorTarget(2048, 2048, kHdrFormat);
    m_BlurTemporary[1] = CreateColorTarget(1024, 2048, kHdrFormat);
    m_BlurTemporary[2] = CreateColorTarget(1024, 1024, kHdrFormat);
    m_BlurTemporary[3] = CreateColorTarget(512, 1024, kHdrFormat);

    m_HighResolutionColor = CreateColorTarget(kHighResolutionWidth, kHighResolutionHeight, kHdrFormat);
    m_HighResolutionDepth = CreateDepthTarget(kHighResolutionWidth, kHighResolutionHeight);
    m_BloomTemporary[0] = CreateColorTarget(1280, 1440, kHdrFormat);
    m_BloomTemporary[1] = CreateColorTarget(1280, 720, kHdrFormat);
    m_BloomTemporary[2] = CreateColorTarget(640, 720, kHdrFormat);
}

void App::BuildRootSignature()
{
    D3D12_DESCRIPTOR_RANGE range{};
    range.RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
    range.NumDescriptors = kSlotCount;
    range.OffsetInDescriptorsFromTableStart = 0;

    D3D12_ROOT_PARAMETER parameters[4]{};
    for (int i = 0; i < 3; ++i)
    {
        parameters[i].ParameterType = D3D12_ROOT_PARAMETER_TYPE_CBV;
        parameters[i].Descriptor.ShaderRegister = i;
        parameters[i].ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;
    }
    parameters[3].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
    parameters[3].DescriptorTable.NumDescriptorRanges = 1;
    parameters[3].DescriptorTable.pDescriptorRanges = &range;
    parameters[3].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;

    D3D12_STATIC_SAMPLER_DESC samplers[2]{};
    samplers[0].Filter = D3D12_FILTER_MIN_MAG_MIP_LINEAR;
    samplers[0].AddressU = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
    samplers[0].AddressV = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
    samplers[0].AddressW = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
    samplers[0].MaxAnisotropy = 1;
    samplers[0].ComparisonFunc = D3D12_COMPARISON_FUNC_NEVER;
    samplers[0].MaxLOD = D3D12_FLOAT32_MAX;
    samplers[0].ShaderRegister = 0;
    samplers[0].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
    samplers[1] = samplers[0];
    samplers[1].Filter = D3D12_FILTER_COMPARISON_MIN_MAG_LINEAR_MIP_POINT;
    samplers[1].ComparisonFunc = D3D12_COMPARISON_FUNC_LESS_EQUAL;
    samplers[1].AddressU = D3D12_TEXTURE_ADDRESS_MODE_BORDER;
    samplers[1].AddressV = D3D12_TEXTURE_ADDRESS_MODE_BORDER;
    samplers[1].AddressW = D3D12_TEXTURE_ADDRESS_MODE_BORDER;
    samplers[1].BorderColor = D3D12_STATIC_BORDER_COLOR_OPAQUE_WHITE;
    samplers[1].ShaderRegister = 1;

    D3D12_ROOT_SIGNATURE_DESC description{};
    description.NumParameters = 4;
    description.pParameters = parameters;
    description.NumStaticSamplers = 2;
    description.pStaticSamplers = samplers;
    description.Flags = D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT;

    ComPtr<ID3DBlob> serialized;
    ComPtr<ID3DBlob> errors;
    HRESULT result = D3D12SerializeRootSignature(&description, D3D_ROOT_SIGNATURE_VERSION_1, &serialized, &errors);
    if (FAILED(result))
    {
        const char* message = errors ? static_cast<const char*>(errors->GetBufferPointer()) : "?";
        throw std::runtime_error(std::string("root signature: ") + message);
    }
    ThrowIfFailed(m_Device->CreateRootSignature(0, serialized->GetBufferPointer(), serialized->GetBufferSize(), IID_PPV_ARGS(&m_RootSignature)));
}

ComPtr<ID3DBlob> App::CompileShaderFile(const std::string& stem, bool vertexStage)
{
    std::string key = stem + (vertexStage ? "|vs" : "|ps");
    auto cached = m_Shaders.find(key);
    if (cached != m_Shaders.end())
    {
        return cached->second;
    }
    std::string source = "#define SHADER_" + stem + " 1\n" + D3DUtil::ReadText(std::string(kShaderDirectory) + "Common.hlsl")
                       + "\n#line 1 \"" + stem + ".hlsl\"\n" + D3DUtil::ReadText(std::string(kShaderDirectory) + stem + ".hlsl");
    ComPtr<ID3DBlob> code = D3DUtil::CompileShader(source, stem + ".hlsl", vertexStage ? "VS" : "PS", vertexStage ? "vs_5_1" : "ps_5_1");
    m_Shaders[key] = code;
    return code;
}

void App::BuildShadersAndInputLayout()
{
    for (const PipelineDescription& pipeline : kPipelineDescriptions)
    {
        CompileShaderFile(pipeline.VertexShader, true);
        if (pipeline.ColorFormat != DXGI_FORMAT_UNKNOWN)
        {
            CompileShaderFile(pipeline.PixelShader, false);
        }
    }

    m_InputLayout = {
        {"POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, offsetof(Vertex, Position), D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
        {"NORMAL", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, offsetof(Vertex, Normal), D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
        {"TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, offsetof(Vertex, TextureCoordinate), D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
    };
}

const NvidiaMesh& App::FindMesh(const std::vector<NvidiaMesh>& meshes, const std::string& name)
{
    for (const NvidiaMesh& mesh : meshes)
    {
        if (mesh.Name == name)
        {
            return mesh;
        }
    }
    throw std::runtime_error("mesh " + name + " not found in geo_Skin1.nmb");
}

SubmeshGeometry App::AppendMesh(std::vector<Vertex>& vertices, std::vector<uint32_t>& indices, const std::vector<Vertex>& meshVertices,
                                const std::vector<uint32_t>& meshIndices)
{
    SubmeshGeometry submesh;
    submesh.IndexCount = UINT(meshIndices.size());
    submesh.StartIndexLocation = UINT(indices.size());
    submesh.BaseVertexLocation = INT(vertices.size());
    vertices.insert(vertices.end(), meshVertices.begin(), meshVertices.end());
    indices.insert(indices.end(), meshIndices.begin(), meshIndices.end());
    return submesh;
}

SubmeshGeometry App::AppendNvidiaMesh(std::vector<Vertex>& vertices, std::vector<uint32_t>& indices, const NvidiaMesh& mesh)
{
    std::vector<Vertex> meshVertices;
    for (const NvidiaVertex& source : mesh.Vertices)
    {
        Vertex vertex;
        vertex.Position = {source.Position[0], source.Position[1], source.Position[2]};
        vertex.Normal = {source.Normal[0], source.Normal[1], source.Normal[2]};
        vertex.TextureCoordinate = {source.TextureCoordinate[0], source.TextureCoordinate[1]};
        meshVertices.push_back(vertex);
    }
    return AppendMesh(vertices, indices, meshVertices, mesh.Indices);
}

SubmeshGeometry App::AppendSkybox(std::vector<Vertex>& vertices, std::vector<uint32_t>& indices)
{
    const float size = 1000.0f;
    std::vector<Vertex> corners;
    for (int i = 0; i < 8; ++i)
    {
        Vertex corner;
        corner.Position = {i & 1 ? size : -size, i & 2 ? size : -size, i & 4 ? size : -size};
        corner.Normal = {0.0f, 0.0f, 0.0f};
        corner.TextureCoordinate = {0.0f, 0.0f};
        corners.push_back(corner);
    }
    const std::vector<uint32_t> triangles = {0, 1, 3, 0, 3, 2, 4, 6, 7, 4, 7, 5, 0, 2, 6, 0, 6, 4, 1, 5, 7, 1, 7, 3, 0, 4, 5, 0, 5, 1, 2, 3, 7, 2, 7, 6};
    return AppendMesh(vertices, indices, corners, triangles);
}

void App::BuildGeometry()
{
    std::vector<NvidiaMesh> meshes = LoadNvidiaGeometry(std::string(kModelsDirectory) + "geo_Skin1.nmb");

    std::vector<Vertex> vertices;
    std::vector<uint32_t> indices;
    m_HeadSubmesh = AppendNvidiaMesh(vertices, indices, FindMesh(meshes, "AdrianHeadShape"));
    m_LashesSubmesh = AppendNvidiaMesh(vertices, indices, FindMesh(meshes, "lashesShape"));
    m_QuadSubmesh = AppendNvidiaMesh(vertices, indices, FindMesh(meshes, "quadProxy_geo"));
    m_SkyboxSubmesh = AppendSkybox(vertices, indices);

    const UINT vertexBufferByteSize = UINT(vertices.size() * sizeof(Vertex));
    const UINT indexBufferByteSize = UINT(indices.size() * sizeof(uint32_t));
    m_Geometry.VertexBufferGpu = D3DUtil::CreateDefaultBuffer(m_Device.Get(), m_CommandList.Get(), vertices.data(), vertexBufferByteSize, m_Geometry.VertexBufferUploader);
    m_Geometry.IndexBufferGpu = D3DUtil::CreateDefaultBuffer(m_Device.Get(), m_CommandList.Get(), indices.data(), indexBufferByteSize, m_Geometry.IndexBufferUploader);
    m_Geometry.VertexByteStride = sizeof(Vertex);
    m_Geometry.VertexBufferByteSize = vertexBufferByteSize;
    m_Geometry.IndexFormat = DXGI_FORMAT_R32_UINT;
    m_Geometry.IndexBufferByteSize = indexBufferByteSize;
}

void App::BuildMaterials()
{
    m_SkinMaterial.MaterialConstantBufferIndex = 0;
    MaterialConstants& skin = m_SkinMaterial.Constants;
    skin.DiffuseMix = {0.5f, 0.0f, 0.0f, 0.0f};
    skin.DiffuseBrightness = {6.05646992f, 0.0f, 0.0f, 0.0f};
    skin.DiffuseTweak = {0.80232197f, 1.31096005f, 0.877970994f, 0.0f};
    skin.AlbedoGamma = {2.41751003f, 0.0f, 0.0f, 0.0f};
    skin.AlbedoLerp = {-0.0548885018f, 0.0f, 0.0f, 0.0f};
    skin.SpecularAmount = {1.03389001f, 0.0f, 0.0f, 0.0f};
    skin.SpecularColor = {0.719794989f, 0.575374007f, 0.245268002f, 0.0f};
    skin.GaussWeight[0] = {0.651022971f, 0.761058986f, 0.661338985f, 0.0f};
    skin.GaussWeight[1] = {0.278154999f, 0.560714006f, 0.350605994f, 0.0f};
    skin.GaussWeight[2] = {0.32886999f, 0.32886999f, 0.0f, 0.0f};
    skin.GaussWeight[3] = {0.31437999f, 0.0f, 0.0f, 0.0f};
    skin.GaussWeight[4] = {1.0f, 0.00618937984f, 0.00618937984f, 0.0f};
    skin.GaussWeight[5] = {0.220193997f, 0.0f, 0.0f, 0.0f};
}

void App::BuildRenderItems()
{
    m_HeadItem.ObjectConstantBufferIndex = 0;
    m_HeadItem.Geometry = &m_Geometry;
    m_HeadItem.Submesh = m_HeadSubmesh;

    m_LashesItem.ObjectConstantBufferIndex = 1;
    m_LashesItem.Geometry = &m_Geometry;
    m_LashesItem.Submesh = m_LashesSubmesh;

    m_QuadItem.ObjectConstantBufferIndex = 2;
    m_QuadItem.Geometry = &m_Geometry;
    m_QuadItem.Submesh = m_QuadSubmesh;

    m_SkyboxItem.ObjectConstantBufferIndex = 3;
    m_SkyboxItem.Geometry = &m_Geometry;
    m_SkyboxItem.Submesh = m_SkyboxSubmesh;
}

void App::BuildLightsAndCameras()
{
    for (int i = 0; i < kLightCount; ++i)
    {
        const LightRig& lightRig = kLightRigs[i];
        XMMATRIX orbit = NodeMatrix(lightRig.OrbitRotation, {0.0f, 0.0f, 0.0f});

        XMFLOAT4X4 lightWorld;
        XMStoreFloat4x4(&lightWorld, NodeMatrix({0.0f, 0.0f, 0.0f}, lightRig.Offset) * orbit);
        m_LightPosition[i] = {lightWorld._41, lightWorld._42, lightWorld._43, 1.0f};

        Camera& shadow = m_ShadowCamera[i];
        XMStoreFloat4x4(&shadow.World, NodeMatrix({0.0f, kShadowCameraYaw, 0.0f}, kShadowCameraOffset) * orbit);
        shadow.FieldOfView = lightRig.ShadowFieldOfView;
        shadow.Aspect = 1.0f;
        shadow.NearPlane = kShadowNearPlane;
        shadow.FarPlane = kShadowFarPlane;
    }

    m_MainCamera.FieldOfView = kMainFieldOfView;
    m_MainCamera.Aspect = float(kHighResolutionWidth) / float(kHighResolutionHeight);
    m_MainCamera.NearPlane = kMainNearPlane;
    m_MainCamera.FarPlane = kMainFarPlane;
    m_Radius = kHeadRadius / std::sin(m_MainCamera.FieldOfView / 2.0f);
}

void App::BuildFrameResources()
{
    for (int i = 0; i < kFrameResourceCount; ++i)
    {
        m_FrameResources.push_back(std::make_unique<FrameResource>(m_Device.Get(), kPassCount, kObjectCount, 1));
    }
}

void App::BuildPipelineStates()
{
    for (int i = 0; i < kPipelineCount; ++i)
    {
        const PipelineDescription& pipeline = kPipelineDescriptions[i];
        bool depthOnly = pipeline.ColorFormat == DXGI_FORMAT_UNKNOWN;
        ComPtr<ID3DBlob> vertexShader = CompileShaderFile(pipeline.VertexShader, true);
        ComPtr<ID3DBlob> pixelShader;
        if (!depthOnly)
        {
            pixelShader = CompileShaderFile(pipeline.PixelShader, false);
        }

        D3D12_GRAPHICS_PIPELINE_STATE_DESC description{};
        description.pRootSignature = m_RootSignature.Get();
        description.VS = {vertexShader->GetBufferPointer(), vertexShader->GetBufferSize()};
        if (pixelShader)
        {
            description.PS = {pixelShader->GetBufferPointer(), pixelShader->GetBufferSize()};
        }
        description.InputLayout = {m_InputLayout.data(), UINT(m_InputLayout.size())};
        description.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
        description.SampleMask = UINT_MAX;
        description.SampleDesc.Count = 1;
        description.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID;
        description.RasterizerState.CullMode = D3D12_CULL_MODE_NONE;
        description.RasterizerState.DepthClipEnable = TRUE;
        description.BlendState.RenderTarget[0].RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL;
        description.DepthStencilState.DepthEnable = pipeline.DepthTest;
        description.DepthStencilState.DepthWriteMask = pipeline.DepthTest ? D3D12_DEPTH_WRITE_MASK_ALL : D3D12_DEPTH_WRITE_MASK_ZERO;
        description.DepthStencilState.DepthFunc = D3D12_COMPARISON_FUNC_LESS;
        description.NumRenderTargets = depthOnly ? 0 : 1;
        description.RTVFormats[0] = pipeline.ColorFormat;
        description.DSVFormat = pipeline.DepthFormat;
        ThrowIfFailed(m_Device->CreateGraphicsPipelineState(&description, IID_PPV_ARGS(&m_PipelineStates[i])));
    }
}

void App::UploadTexture(Texture& texture, const std::vector<NvidiaTextureLevel>& subresources, UINT mipLevels, UINT arraySize)
{
    D3D12_RESOURCE_DESC description = texture.Resource->GetDesc();
    UINT count = mipLevels * arraySize;
    std::vector<D3D12_PLACED_SUBRESOURCE_FOOTPRINT> footprints(count);
    std::vector<UINT> rows(count);
    std::vector<UINT64> rowSizes(count);
    UINT64 total = 0;
    m_Device->GetCopyableFootprints(&description, 0, count, 0, footprints.data(), rows.data(), rowSizes.data(), &total);

    texture.UploadHeap = D3DUtil::CreateBuffer(m_Device.Get(), total, D3D12_HEAP_TYPE_UPLOAD, D3D12_RESOURCE_STATE_GENERIC_READ);
    uint8_t* mapped;
    D3D12_RANGE none{0, 0};
    ThrowIfFailed(texture.UploadHeap->Map(0, &none, reinterpret_cast<void**>(&mapped)));
    for (UINT i = 0; i < count; ++i)
    {
        const NvidiaTextureLevel& image = subresources[i];
        for (UINT row = 0; row < rows[i]; ++row)
        {
            uint8_t* destination = mapped + footprints[i].Offset + size_t(row) * footprints[i].Footprint.RowPitch;
            const uint8_t* source = &image.Bytes[size_t(row) * image.Width * image.BytesPerPixel];
            std::memcpy(destination, source, size_t(image.Width) * image.BytesPerPixel);
        }
    }
    texture.UploadHeap->Unmap(0, nullptr);

    Transition(texture, D3D12_RESOURCE_STATE_COPY_DEST);
    for (UINT i = 0; i < count; ++i)
    {
        D3D12_TEXTURE_COPY_LOCATION destination{};
        destination.pResource = texture.Resource.Get();
        destination.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
        destination.SubresourceIndex = i;
        D3D12_TEXTURE_COPY_LOCATION source{};
        source.pResource = texture.UploadHeap.Get();
        source.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
        source.PlacedFootprint = footprints[i];
        m_CommandList->CopyTextureRegion(&destination, 0, 0, 0, &source, nullptr);
    }
    Transition(texture, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
}

Texture App::CreateFileTexture(const std::string& path)
{
    std::vector<NvidiaTextureLevel> levels = LoadNvidiaTexture(path);

    Texture texture;
    texture.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    texture.Width = levels[0].Width;
    texture.Height = levels[0].Height;
    D3D12_HEAP_PROPERTIES heap{};
    heap.Type = D3D12_HEAP_TYPE_DEFAULT;
    D3D12_RESOURCE_DESC description = D3DUtil::Texture2DDescription(texture.Width, texture.Height, UINT(levels.size()), 1, texture.Format, D3D12_RESOURCE_FLAG_NONE);
    ThrowIfFailed(m_Device->CreateCommittedResource(&heap, D3D12_HEAP_FLAG_NONE, &description, D3D12_RESOURCE_STATE_COMMON, nullptr, IID_PPV_ARGS(&texture.Resource)));
    texture.State = D3D12_RESOURCE_STATE_COMMON;
    UploadTexture(texture, levels, UINT(levels.size()), 1);

    D3D12_SHADER_RESOURCE_VIEW_DESC view{};
    view.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
    view.Format = texture.Format;
    view.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
    view.Texture2D.MipLevels = UINT(levels.size());
    texture.ShaderResourceView = AllocateShaderResourceView();
    m_Device->CreateShaderResourceView(texture.Resource.Get(), &view, ShaderResourceViewCpu(texture.ShaderResourceView));
    return texture;
}

Texture App::CreateCube(DXGI_FORMAT format, UINT faceSize, UINT mipLevels, const std::vector<NvidiaTextureLevel>& subresources)
{
    Texture texture;
    texture.Format = format;
    texture.Width = faceSize;
    texture.Height = faceSize;
    D3D12_HEAP_PROPERTIES heap{};
    heap.Type = D3D12_HEAP_TYPE_DEFAULT;
    D3D12_RESOURCE_DESC description = D3DUtil::Texture2DDescription(faceSize, faceSize, mipLevels, 6, format, D3D12_RESOURCE_FLAG_NONE);
    ThrowIfFailed(m_Device->CreateCommittedResource(&heap, D3D12_HEAP_FLAG_NONE, &description, D3D12_RESOURCE_STATE_COMMON, nullptr, IID_PPV_ARGS(&texture.Resource)));
    UploadTexture(texture, subresources, mipLevels, 6);

    D3D12_SHADER_RESOURCE_VIEW_DESC view{};
    view.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
    view.Format = format;
    view.ViewDimension = D3D12_SRV_DIMENSION_TEXTURECUBE;
    view.TextureCube.MipLevels = mipLevels;
    texture.ShaderResourceView = AllocateShaderResourceView();
    m_Device->CreateShaderResourceView(texture.Resource.Get(), &view, ShaderResourceViewCpu(texture.ShaderResourceView));
    return texture;
}

Texture App::CreateEnvironmentCube(const std::string& path)
{
    NvidiaCubeMap cube = LoadNvidiaEnvironment(path);
    return CreateCube(DXGI_FORMAT_R16G16B16A16_FLOAT, cube.FaceSize, cube.MipLevels, cube.Levels);
}

Texture App::CreateColorTarget(UINT width, UINT height, DXGI_FORMAT format)
{
    Texture texture;
    texture.Width = width;
    texture.Height = height;
    texture.Format = format;
    D3D12_HEAP_PROPERTIES heap{};
    heap.Type = D3D12_HEAP_TYPE_DEFAULT;
    D3D12_CLEAR_VALUE clear{};
    clear.Format = format;
    D3D12_RESOURCE_DESC description = D3DUtil::Texture2DDescription(width, height, 1, 1, format, D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET);
    ThrowIfFailed(m_Device->CreateCommittedResource(&heap, D3D12_HEAP_FLAG_NONE, &description, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, &clear, IID_PPV_ARGS(&texture.Resource)));
    texture.State = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;

    D3D12_SHADER_RESOURCE_VIEW_DESC view{};
    view.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
    view.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
    view.Texture2D.MipLevels = 1;
    view.Format = format;
    texture.ShaderResourceView = AllocateShaderResourceView();
    m_Device->CreateShaderResourceView(texture.Resource.Get(), &view, ShaderResourceViewCpu(texture.ShaderResourceView));

    texture.RenderTargetView = AllocateRenderTargetView();
    m_Device->CreateRenderTargetView(texture.Resource.Get(), nullptr, RenderTargetViewCpu(texture.RenderTargetView));
    return texture;
}

Texture App::CreateDepthTarget(UINT width, UINT height)
{
    Texture texture = D3DUtil::CreateDepthTexture(m_Device.Get(), width, height);
    texture.ShaderResourceView = AllocateShaderResourceView();
    texture.DepthStencilView = AllocateDepthStencilView();
    D3DUtil::CreateDepthViews(m_Device.Get(), texture, ShaderResourceViewCpu(texture.ShaderResourceView), DepthStencilViewCpu(texture.DepthStencilView));
    return texture;
}

int WINAPI WinMain(HINSTANCE appInstance, HINSTANCE, PSTR, int)
{
    try
    {
        App app(appInstance);
        if (!app.Initialize())
        {
            return 0;
        }
        return app.Run();
    }
    catch (const std::exception& exception)
    {
        MessageBoxA(nullptr, exception.what(), "NVIDIA Human Head", MB_OK | MB_ICONERROR);
        return 2;
    }
}
