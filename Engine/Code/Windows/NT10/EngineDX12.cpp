//==============================================================================================================================================================================
/// \file
/// \brief     Engine windows dx12 implementation
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================

#include "lEngineWindows.h"
#include "lFolderFileSystem.h"
#include "lTexture.h"
#include "lShader.h"
#include "lMesh.h"
#include "lEngine.h"
#include "lDrawPrimitive.h"
#include "lSetCamera.h"
#include "lHandleTable.h"

#include "EngineWindows.h"

// helpers headers
#include "EngineFramework.h"
#include "DeviceResources.h"
#include "DynamicDescriptorHeap.h"
#include "StepTimer.h"
#include "DDS.h"

#ifdef EDITOR
// ImGui editor support
#include "lImGuiLibDX12.h"
#endif

using namespace DX;
using namespace DirectX;
using namespace SimpleMath;
using namespace Lumen;

/// \cond
#include <deque>
/// \endcond

using Microsoft::WRL::ComPtr;

/// Lumen Windows::NT10 namespace
namespace Lumen::Windows::NT10
{
    /// Engine windows DX12 implementation
    class EngineDX12 : public Windows::EngineWindows, public DX::IDeviceNotify
    {
        CLASS_NO_COPY_MOVE(EngineDX12);

    public:
        /// constructs an engine
        explicit EngineDX12();

        /// destroys engine
        ~EngineDX12() override;

        /// set configuration
        bool Config(const Object &config) override;

        /// initialization and management
        bool Initialize() override;

#ifdef EDITOR
        /// check if initialized
        bool Initialized() override { return mInitialized; }
#endif

        /// shutdown
        void Shutdown() override;

        // basic game loop
        bool Run(std::function<bool()> update, std::function<void()> preRender) override;

        // get elapsed time since last run
        float GetElapsedTime() override;

        // IDeviceNotify
        void OnDeviceLost() override;
        void OnDeviceRestored() override;

        /// create new resources
        bool CreateNewResources();

        /// destroy the released resources the GPU is done with, or all of them
        void CleanupResources(bool all);

        // messages
        void OnActivated();
        void OnDeactivated();
        void OnSuspending();
        void OnResuming();
        void OnWindowMoved();
        void OnDisplayChange();
        void OnWindowSizeChanged(int width, int height);

        // get fullscreen size
        void GetFullscreenSize(int &width, int &height) const noexcept override;

        /// post event
        void PostEvent(EventUniquePtr event) override;

        /// post render command
        void PostRenderCommand(RenderCommandUniquePtr renderCommand) override;

        /// create a texture
        Id::Type CreateTexture(const TexturePtr &texture, int width, int height) override;

        /// release a texture
        void ReleaseTexture(Id::Type texId) override;

        /// the textures are uploaded again after a lost device
        bool ReloadsTextureData() const override { return true; }

        /// create a shader
        Id::Type CreateShader(const ShaderPtr &shader) override;

        /// release a shader
        void ReleaseShader(Id::Type shaderId) override;

        /// create a mesh
        Id::Type CreateMesh(const MeshPtr &mesh) override;

        /// release a mesh
        void ReleaseMesh(Id::Type meshId) override;

        /// set render texture size
        void SetRenderTextureSize(Id::Type texId, Math::Int2 size) override;

        /// get render texture id
        qword GetRenderTextureHandle(Id::Type texId) override;

    private:
        void Render();

        void CreateNewDeviceDependentResources();
        void CreateNewWindowSizeDependentResources();

        void CreateDeviceDependentResources();
        void CreateWindowSizeDependentResources();

#ifdef EDITOR
        /// initialize the ImGui renderer backend on the current device
        void InitializeImGuiRenderer();

        /// initialized
        bool mInitialized = false;

        /// ImGui monitor scale information
        float mMainScale = 1.f;
#endif

        // device resources
        std::unique_ptr<DX::DeviceResources> mDeviceResources;

        // rendering loop timer
        StepTimer mTimer;

        std::unique_ptr<GraphicsMemory> mGraphicsMemory;
        std::unique_ptr<CommonStates> mStates;

        SimpleMath::Matrix mView;
        SimpleMath::Matrix mProj;

        /// width over height of the scene target
        float mAspect = 1.f;

        /// color the scene target is cleared with
        SimpleMath::Color mBackgroundColor { Colors::CornflowerBlue.v };

        /// descriptors kept for the scene render targets and the editor UI, textures can not use them (a game build has neither)
#ifdef EDITOR
        static constexpr int cReservedDescriptors = 16;
#else
        static constexpr int cReservedDescriptors = 0;
#endif

        std::unique_ptr<DynamicDescriptorHeap> mResourceDescriptors;

        /// render target resources (Scene -> Texture)
        int mSceneWidth = 0;
        int mSceneHeight = 0;
        bool mSceneNeedsResize = false;
        Microsoft::WRL::ComPtr<ID3D12Resource> mSceneRenderTarget;
        Microsoft::WRL::ComPtr<ID3D12Resource> mSceneDepthStencil;
        Microsoft::WRL::ComPtr<ID3D12DescriptorHeap> mSceneRTVHeap;
        Microsoft::WRL::ComPtr<ID3D12DescriptorHeap> mSceneDSVHeap;
        DynamicDescriptorHeap::IndexType mSceneSRVIndex = DynamicDescriptorHeap::InvalidIndex;
        DynamicDescriptorHeap::IndexType mSceneDSVIndex = DynamicDescriptorHeap::InvalidIndex;
        D3D12_RESOURCE_STATES mSceneState = D3D12_RESOURCE_STATE_COMMON;
        D3D12_RESOURCE_STATES mSceneDepthState = D3D12_RESOURCE_STATE_COMMON;

        /// color the scene target was created with, its optimized clear value
        SimpleMath::Color mSceneClearColor;

        /// mesh, with the shape built for it on the device
        struct MeshData
        {
            MeshWeakPtr mMesh;
            std::unique_ptr<GeometricPrimitive> mShape;
        };

        /// shader, with the effect built for it on the device
        struct ShaderData
        {
            ShaderWeakPtr mShader;
            std::unique_ptr<IEffect> mEffect;
        };

        /// texture, with the resource and the descriptor made for it on the device
        struct TextureData
        {
            TextureWeakPtr mTexture;
            DynamicDescriptorHeap::IndexType mIndex = DynamicDescriptorHeap::InvalidIndex;
            Microsoft::WRL::ComPtr<ID3D12Resource> mResource;
            int mWidth = 0;
            int mHeight = 0;
        };

        /// meshes, shaders and textures by handle, a handle that was released is not found again
        HandleTable<MeshData> mMeshes;
        HandleTable<ShaderData> mShaders;
        HandleTable<TextureData> mTextures;

        /// handles of what waits for its device objects, they are built before the next frame is drawn, a handle released meanwhile is skipped
        std::vector<Id::Type> mNewMeshes;
        std::vector<Id::Type> mNewShaders;
        std::vector<Id::Type> mNewTextures;

        /// device objects of a released mesh, shader or texture, kept until the GPU is done with the frames that may still use them
        struct ReleasedResource
        {
            UINT64 mFence = 0;
            std::unique_ptr<GeometricPrimitive> mShape;
            std::unique_ptr<IEffect> mEffect;
            Microsoft::WRL::ComPtr<ID3D12Resource> mResource;
            DynamicDescriptorHeap::IndexType mIndex = DynamicDescriptorHeap::InvalidIndex;
        };

        /// released resources, in the order of their fence values
        std::deque<ReleasedResource> mReleasedResources;

        /// keep the device objects of a released resource until the GPU has finished the frame in progress
        void ReleaseLater(ReleasedResource &&released);

        std::vector<RenderCommandUniquePtr> mRenderCommands;
    };

    /// constructs an engine
    EngineDX12::EngineDX12() : Windows::EngineWindows(), mDeviceResources(std::make_unique<DeviceResources>())
    {
        // TODO: Provide parameters for swapchain format, depth/stencil format, and backbuffer count.
        //   Add DeviceResources::c_AllowTearing to opt-in to variable rate displays.
        //   Add DeviceResources::c_EnableHDR for HDR10 display.
        mDeviceResources->RegisterDeviceNotify(this);
    }

    /// destroys engine
    EngineDX12::~EngineDX12()
    {
        if (mDeviceResources)
        {
            mDeviceResources->WaitForGpu();
        }
    }

    /// set configuration
    bool EngineDX12::Config(const Object &config)
    {
        if (config.Type() != Windows::Config::Type())
        {
#ifdef TYPEINFO
            DebugLog::Error("Config engine, unknown config type: {}", config.Type().mName);
#else
            DebugLog::Error("Config engine, unknown config hash type: 0x{:08X}", config.Type());
#endif
            return false;
        }

        // call set configuration
        if (!EngineWindows::Config(config))
        {
            return false;
        }

        return true;
    }

    /// initialize the Direct3D resources required to run
    bool EngineDX12::Initialize()
    {
#ifdef EDITOR
        // make sure we have the required assets for the editor
        if (!std::filesystem::exists(Lumen::ImGuiLib::gMaterialIconsFontFilename))
        {
            Lumen::DebugLog::Error("EngineDX12::Initialize font file does not exist, {}", Lumen::ImGuiLib::gMaterialIconsFontFilename);
            return false;
        }

        // make process DPI aware and obtain main monitor scale
        ImGui_ImplWin32_EnableDpiAwareness();
        mMainScale = ImGui_ImplWin32_GetDpiScaleForMonitor(::MonitorFromPoint(POINT { 0, 0 }, MONITOR_DEFAULTTOPRIMARY));
#endif

        HWND window = EngineWindows::GetWindow();
#ifdef EDITOR
        /// get cached settings
        Engine::Settings settings = GetSettings();
        mSceneWidth = settings.mWidth;
        mSceneHeight = settings.mHeight;
#else
        RECT rc;
        GetClientRect(window, &rc);
        OnWindowSizeChanged(rc.right - rc.left, rc.bottom - rc.top);
        mSceneWidth = rc.right - rc.left;
        mSceneHeight = rc.bottom - rc.top;
#endif
        mSceneNeedsResize = false;
        mDeviceResources->SetWindow(window, mSceneWidth, mSceneHeight);

        mDeviceResources->CreateDeviceResources();
        CreateDeviceDependentResources();

        mDeviceResources->CreateWindowSizeDependentResources();
        CreateWindowSizeDependentResources();

#ifdef EDITOR
        // --------------------------------------------------------------
        //  Initialize Dear ImGui Resources
        // --------------------------------------------------------------

        // setup Dear ImGui context
        IMGUI_CHECKVERSION();
        ImGui::CreateContext();
        ImGuiIO &io = ImGui::GetIO();
        io.IniFilename = nullptr;                                 // Disable ini file
        io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;     // Enable Keyboard Controls
        io.ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad;      // Enable Gamepad Controls
        io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;         // Enable Docking
        io.ConfigFlags |= ImGuiConfigFlags_ViewportsEnable;       // Enable Multi-Viewport / Platform Windows
        //io.ConfigViewportsNoAutoMerge = true;
        //io.ConfigViewportsNoTaskBarIcon = true;

        // load ImGui settings
        std::string combinedImGuiIni;
        for (const auto &line : settings.mImGuiIni)
        {
            combinedImGuiIni += line;
            combinedImGuiIni += '\n';
        }
        ImGui::LoadIniSettingsFromMemory(combinedImGuiIni.c_str(), combinedImGuiIni.size());

        // setup scaling
        ImGuiStyle &style = ImGui::GetStyle();
        style.ScaleAllSizes(mMainScale);        // Bake a fixed style scale. (until we have a solution for dynamic style scaling, changing this requires resetting Style + calling this again)
        style.FontScaleDpi = mMainScale;        // Set initial font scale. (using io.ConfigDpiScaleFonts=true makes this unnecessary. We leave both here for documentation purpose)
        io.ConfigDpiScaleFonts = true;          // [Experimental] Automatically overwrite style.FontScaleDpi in Begin() when Monitor DPI changes. This will scale fonts but _NOT_ scale sizes/padding for now.
        io.ConfigDpiScaleViewports = true;      // [Experimental] Scale Dear ImGui and Platform Windows when Monitor DPI changes.

        // when viewports are enabled we tweak WindowRounding/WindowBg so platform windows can look identical to regular ones
        if (io.ConfigFlags & ImGuiConfigFlags_ViewportsEnable)
        {
            style.WindowRounding = 0.0f;
            style.Colors[ImGuiCol_WindowBg].w = 1.0f;
        }

        // Setup Platform/Renderer backends
        ImGui_ImplWin32_Init(window);
        InitializeImGuiRenderer();

        // Merge Material Icons PUA range
        io.Fonts->AddFontDefault(); // ensures a base font exists
        ImFontConfig imFontConfig;
        imFontConfig.MergeMode = true;
        imFontConfig.PixelSnapH = true;
        imFontConfig.GlyphOffset.y = Lumen::ImGuiLib::gMaterialIconsIconsGlyphOffset;
        Lumen::ImGuiLib::gMaterialIconsFont = io.Fonts->AddFontFromFileTTF(Lumen::ImGuiLib::gMaterialIconsFontFilename, Lumen::ImGuiLib::gMaterialIconsFontSize, &imFontConfig,
            Lumen::ImGuiLib::gMaterialIconsIconsRanges);
        ImGui_ImplDX12_CreateDeviceObjects(); // build font atlas

        // mark initialized (after this point, we can start processing file change callbacks and trigger events)
        mInitialized = true;
#endif

        // call base initialize
        if (!EngineWindows::Initialize())
        {
            return false;
        }

#ifdef EDITOR
        // trigger initial window size changed to setup ImGui
        RECT rc;
        GetClientRect(window, &rc);
        OnWindowSizeChanged(rc.right - rc.left, rc.bottom - rc.top);
#endif

        return true;
    }

#ifdef EDITOR
    /// initialize the ImGui renderer backend on the current device, also called after a lost device is restored
    void EngineDX12::InitializeImGuiRenderer()
    {
        // for backbuffer count
        DXGI_SWAP_CHAIN_DESC swapChainDesc = {};
        mDeviceResources->GetSwapChain()->GetDesc(&swapChainDesc);

        // Setup Dear ImGui DirectX12 backend
        ImGui_ImplDX12_InitInfo init_info = {};
        init_info.Device = mDeviceResources->GetD3DDevice();
        init_info.CommandQueue = mDeviceResources->GetCommandQueue();
        init_info.NumFramesInFlight = swapChainDesc.BufferCount;
        init_info.RTVFormat = mDeviceResources->GetBackBufferFormat();
        init_info.DSVFormat = mDeviceResources->GetDepthBufferFormat();
        // Allocating SRV descriptors (for textures) is up to the application, so we provide callbacks.
        // (current version of the backend will only allocate one descriptor, future versions will need to allocate more)
        init_info.SrvDescriptorHeap = mResourceDescriptors->Heap();
        init_info.UserData = static_cast<void *>(mResourceDescriptors.get());
        init_info.SrvDescriptorAllocFn = [](ImGui_ImplDX12_InitInfo *init_info, D3D12_CPU_DESCRIPTOR_HANDLE *out_cpu_handle, D3D12_GPU_DESCRIPTOR_HANDLE *out_gpu_handle)
        {
            DynamicDescriptorHeap *resourceDescriptors = static_cast<DynamicDescriptorHeap *>(init_info->UserData);
            DynamicDescriptorHeap::IndexType index = resourceDescriptors->Allocate(true);
            L_CHECK_MSG(index != DynamicDescriptorHeap::InvalidIndex, "No descriptor left for the editor UI");
            *out_cpu_handle = resourceDescriptors->GetCpuHandle(index);
            *out_gpu_handle = resourceDescriptors->GetGpuHandle(index);
        };
        init_info.SrvDescriptorFreeFn = [](ImGui_ImplDX12_InitInfo *init_info, D3D12_CPU_DESCRIPTOR_HANDLE cpu_handle, D3D12_GPU_DESCRIPTOR_HANDLE gpu_handle)
        {
            DynamicDescriptorHeap *resourceDescriptors = static_cast<DynamicDescriptorHeap *>(init_info->UserData);
            resourceDescriptors->Free(resourceDescriptors->GetIndex(cpu_handle, gpu_handle));
        };
        ImGui_ImplDX12_Init(&init_info);
    }
#endif

    /// create resources
    bool EngineDX12::CreateNewResources()
    {
        CreateNewDeviceDependentResources();
        CreateNewWindowSizeDependentResources();
        return true;
    }

    /// destroy the released resources the GPU is done with, or all of them
    void EngineDX12::CleanupResources(bool all)
    {
        // the queue is in fence order, a resource is destroyed once the GPU has finished the frame that was in progress at its release
        const UINT64 completed = all ? UINT64_MAX : mDeviceResources->GetCompletedFenceValue();
        while (!mReleasedResources.empty() && (mReleasedResources.front().mFence <= completed))
        {
            const ReleasedResource &released = mReleasedResources.front();
            if (mResourceDescriptors && (released.mIndex != DynamicDescriptorHeap::InvalidIndex))
            {
                mResourceDescriptors->Free(released.mIndex);
            }
            mReleasedResources.pop_front();
        }
    }

    /// keep the device objects of a released resource until the GPU has finished the frame in progress
    void EngineDX12::ReleaseLater(ReleasedResource &&released)
    {
        released.mFence = mDeviceResources->GetCurrentFenceValue();
        mReleasedResources.push_back(std::move(released));
    }

    /// shutdown
    void EngineDX12::Shutdown()
    {
        mDeviceResources->WaitForGpu();

        CleanupResources(true);

#ifdef EDITOR
        // Shutdown ImGui first
        ImGui_ImplDX12_Shutdown();
        ImGui_ImplWin32_Shutdown();
        ImGui::DestroyContext();
#endif

        if (mSceneSRVIndex != DynamicDescriptorHeap::InvalidIndex)
        {
            mResourceDescriptors->Free(mSceneSRVIndex);
            mSceneSRVIndex = DynamicDescriptorHeap::InvalidIndex;
        }
        if (mSceneDSVIndex != DynamicDescriptorHeap::InvalidIndex)
        {
            mResourceDescriptors->Free(mSceneDSVIndex);
            mSceneDSVIndex = DynamicDescriptorHeap::InvalidIndex;
        }
        mSceneRenderTarget.Reset();
        mSceneDepthStencil.Reset();

        mNewMeshes.clear();
        mNewShaders.clear();
        mNewTextures.clear();

        // the assets release what they still hold, the release of an asset removes its handle
        for (Id::Type meshId : mMeshes.Handles())
        {
            MeshData *meshData = mMeshes.Find(meshId);
            if (auto meshPtr = meshData ? meshData->mMesh.lock() : nullptr)
            {
                meshPtr->Release();
            }
        }
        L_ASSERT(mMeshes.Empty());

        for (Id::Type shaderId : mShaders.Handles())
        {
            ShaderData *shaderData = mShaders.Find(shaderId);
            if (auto shaderPtr = shaderData ? shaderData->mShader.lock() : nullptr)
            {
                shaderPtr->Release();
            }
        }
        L_ASSERT(mShaders.Empty());

        for (Id::Type texId : mTextures.Handles())
        {
            TextureData *textureData = mTextures.Find(texId);
            if (auto texturePtr = textureData ? textureData->mTexture.lock() : nullptr)
            {
                texturePtr->Release();
            }
        }
        L_ASSERT(mTextures.Empty());

        // the GPU is idle, nothing released above is in use
        CleanupResources(true);
    }

#pragma region Frame Update
    /// executes the basic game loop
    bool EngineDX12::Run(std::function<bool()> update, std::function<void()> preRender)
    {
        bool updateResult = true;

        PIXBeginEvent(PIX_COLOR_DEFAULT, L"Update");
        mTimer.Tick([&]()
        {
            if (updateResult && update)
            {
                updateResult = update();
            }
        });
        PIXEndEvent();
        if (!updateResult)
            return false;

        CleanupResources(false);

        if (!mNewMeshes.empty() || !mNewTextures.empty() || !mNewShaders.empty())
        {
            CreateNewResources();
        }

#ifdef EDITOR
        ImGui_ImplWin32_NewFrame();  // window/input
        ImGui_ImplDX12_NewFrame();   // renderer backend
        ImGui::NewFrame();
#endif

        if (preRender)
        {
            preRender();
        }
        Render();

#ifdef EDITOR
        // allow APC callbacks to run (e.g., file watcher)
        SleepEx(0, TRUE);
#endif
        return true;
    }
#pragma endregion

    // get elapsed time since last run
    float EngineDX12::GetElapsedTime()
    {
        return static_cast<float>(mTimer.GetElapsedSeconds());
    }

#pragma region Frame Render
    /// draws the scene
    void EngineDX12::Render()
    {
        // don't try to render anything before the first Update
        if (mTimer.GetFrameCount() == 0)
        {
            return;
        }

#ifdef EDITOR
        if (mSceneNeedsResize)
        {
            mDeviceResources->WaitForGpu(); // Critical: don't delete resources in use
            CreateWindowSizeDependentResources();
            mSceneNeedsResize = false;
        }
#endif

        // set the view, the projection and the background color from the first camera posted for the frame
        // without a camera the frame keeps a default view and color
        Matrix view = Matrix::CreateLookAt(Vector3(0.f, 1.f, -2.f), Vector3::Zero, Vector3::UnitY);
        Matrix proj = Matrix::CreatePerspectiveFieldOfView(XM_PI / 4.f, mAspect, 0.1f, 10.f);
        mBackgroundColor = Color(Colors::CornflowerBlue.v);
        for (auto &cmd : mRenderCommands)
        {
            if (cmd->Type() == SetCamera::Type())
            {
                auto &camera = static_cast<SetCamera &>(*cmd);

                // the view is the inverse of the camera world matrix, a camera looks along its z axis, so the projection is left handed
                view = Matrix(*camera.mWorld).Invert();
                proj = XMMatrixPerspectiveFovLH(XMConvertToRadians(camera.mFieldOfView), mAspect, camera.mNearPlane, camera.mFarPlane);
                mBackgroundColor = Color(camera.mBackgroundColor.x, camera.mBackgroundColor.y, camera.mBackgroundColor.z, camera.mBackgroundColor.w);
                break;
            }
        }
#ifdef EDITOR
        // the scene target only clears fast with the color it was created with, so it is created again when the color changes,
        // a frame that sets the same color again changes nothing
        if (mBackgroundColor != mSceneClearColor)
        {
            mDeviceResources->WaitForGpu(); // Critical: don't delete resources in use
            CreateWindowSizeDependentResources();
        }
#endif
        if ((view != mView) || (proj != mProj))
        {
            mView = view;
            mProj = proj;
            CreateNewWindowSizeDependentResources();
        }

        // prepare the command list to render a new frame
        mDeviceResources->Prepare();
        auto commandList = mDeviceResources->GetCommandList();

        // get render target view and resource
        // this may be expanded for post effects later like Bloom, Motion Blur, or SSAO, with the use of multiple render targets/ping pong render targets
        D3D12_CPU_DESCRIPTOR_HANDLE targetRtv;
        D3D12_CPU_DESCRIPTOR_HANDLE stencilDsv;
        ID3D12Resource *targetResource;
        ID3D12Resource *stencilResource;
#ifdef EDITOR
        // render to the texture so ImGui can display it in a window
        targetRtv = mSceneRTVHeap->GetCPUDescriptorHandleForHeapStart();
        targetResource = mSceneRenderTarget.Get();
        stencilDsv = mSceneDSVHeap->GetCPUDescriptorHandleForHeapStart();
        stencilResource = mSceneDepthStencil.Get();
#else
        // render directly to the screen's backbuffer
        targetRtv = mDeviceResources->GetRenderTargetView();
        targetResource = mDeviceResources->GetRenderTarget();
        stencilDsv = mDeviceResources->GetDepthStencilView();
        stencilResource = mDeviceResources->GetDepthStencil();
#endif

        ID3D12DescriptorHeap *heaps[] = { mResourceDescriptors->Heap(), mStates->Heap() };
        commandList->SetDescriptorHeaps(static_cast<UINT>(std::size(heaps)), heaps);

        // =================================================================================
        // PASS 1: Render 3D Scene to Texture
        // =================================================================================
        PIXBeginEvent(commandList, PIX_COLOR_DEFAULT, L"Render Scene");
        {
#ifdef EDITOR
            // in editor mode, we MUST transition our custom texture to RENDER_TARGET
            // transition target to RENDER_TARGET state
            // in non-editor mode, DeviceResources::Prepare usually handles this,
            // but being explicit here ensures the logic is robust

            // transition Color Target to RENDER_TARGET
            TransitionResource(commandList, targetResource, mSceneState, D3D12_RESOURCE_STATE_RENDER_TARGET);
            mSceneState = D3D12_RESOURCE_STATE_RENDER_TARGET;

            // transition Depth Target to DEPTH_WRITE
            TransitionResource(commandList, stencilResource, mSceneDepthState, D3D12_RESOURCE_STATE_DEPTH_WRITE);
            mSceneDepthState = D3D12_RESOURCE_STATE_DEPTH_WRITE;
#endif

            commandList->OMSetRenderTargets(1, &targetRtv, FALSE, &stencilDsv);

            // clear
            commandList->ClearRenderTargetView(targetRtv, mBackgroundColor, 0, nullptr);
            commandList->ClearDepthStencilView(stencilDsv, D3D12_CLEAR_FLAG_DEPTH, 1.0f, 0, 0, nullptr);

            // set viewport/scissor
#ifdef EDITOR
            //FIXME TESTING ONLY
            //we should add better multi render target support
            D3D12_VIEWPORT sceneViewport = { 0.0f, 0.0f, (float)mSceneWidth, (float)mSceneHeight, 0.0f, 1.0f };
            D3D12_RECT sceneScissor = { 0, 0, (long)mSceneWidth, (long)mSceneHeight };
            commandList->RSSetViewports(1, &sceneViewport);
            commandList->RSSetScissorRects(1, &sceneScissor);
            //FIXME TESTING ONLY
#else
            auto viewport = mDeviceResources->GetScreenViewport();
            auto scissorRect = mDeviceResources->GetScissorRect();
            commandList->RSSetViewports(1, &viewport);
            commandList->RSSetScissorRects(1, &scissorRect);
#endif

            // draw 3d objects
            for (auto &cmd : mRenderCommands)
            {
                if (cmd->Type() == DrawPrimitive::Type())
                {
                    auto &drawPrimitiveData = static_cast<DrawPrimitive &>(*cmd);

                    SimpleMath::Matrix world(*drawPrimitiveData.mWorld);
                    MeshData *meshData = mMeshes.Find(drawPrimitiveData.mMeshId);
                    ShaderData *shaderData = mShaders.Find(drawPrimitiveData.mShaderId);
                    TextureData *textureData = mTextures.Find(drawPrimitiveData.mTexId);

                    // nothing is drawn unless its mesh, shader and texture are known and built: a handle released after the command was posted
                    // is not found, and a texture has no descriptor when the heap was full
                    if (meshData && meshData->mShape && shaderData && shaderData->mEffect && textureData && (textureData->mIndex != DynamicDescriptorHeap::InvalidIndex))
                    {
                        BasicEffect *basicEffect = static_cast<BasicEffect *>(shaderData->mEffect.get());
                        basicEffect->SetTexture(mResourceDescriptors->GetGpuHandle(textureData->mIndex), mStates->AnisotropicWrap());
                        basicEffect->SetWorld(world);
                        basicEffect->Apply(commandList);
                        meshData->mShape->Draw(commandList);
                    }
                }
            }
            mRenderCommands.clear();
        }
        PIXEndEvent(commandList);

#ifdef EDITOR
        // =================================================================================
        // PASS 2: Render UI / Composite to Back Buffer
        // =================================================================================
        PIXBeginEvent(commandList, PIX_COLOR_DEFAULT, L"Render UI");
        {
            // transition scene texture to SRV so ImGui can read it
            TransitionResource(commandList, targetResource, mSceneState, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
            mSceneState = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;

            // transition Depth Target for ImGui reading
            TransitionResource(commandList, stencilResource, mSceneDepthState, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
            mSceneDepthState = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;

            // switch to the actual back buffer for ImGui
            auto backBufferRtv = mDeviceResources->GetRenderTargetView();
            commandList->OMSetRenderTargets(1, &backBufferRtv, FALSE, nullptr);

            // currently clearing to black
            commandList->ClearRenderTargetView(backBufferRtv, Colors::Black, 0, nullptr);

            // render editor
            ImGui::Render();
            ImGui_ImplDX12_RenderDrawData(ImGui::GetDrawData(), commandList);

            // update and render additional platorm windows
            if (ImGui::GetIO().ConfigFlags & ImGuiConfigFlags_ViewportsEnable)
            {
                ImGui::UpdatePlatformWindows();
                ImGui::RenderPlatformWindowsDefault();
            }
        }
        PIXEndEvent(commandList);
#endif

        // show the new frame
        PIXBeginEvent(PIX_COLOR_DEFAULT, L"Present");
        mDeviceResources->Present();
        mGraphicsMemory->Commit(mDeviceResources->GetCommandQueue());
        PIXEndEvent();
    }
#pragma endregion

#pragma region Message Handlers
    void EngineDX12::OnActivated()
    {
        // TODO: game is becoming active window
    }

    void EngineDX12::OnDeactivated()
    {
        // TODO: game is becoming background window
    }

    void EngineDX12::OnSuspending()
    {
        // TODO: game is being power-suspended (or minimized)
    }

    void EngineDX12::OnResuming()
    {
        mTimer.ResetElapsedTime();

        // TODO: game is being power-resumed (or returning from minimize)
    }

    void EngineDX12::OnWindowMoved()
    {
        auto r = mDeviceResources->GetOutputSize();
        mDeviceResources->WindowSizeChanged(r.right, r.bottom);
    }

    void EngineDX12::OnDisplayChange()
    {
        mDeviceResources->UpdateColorSpace();
    }

    void EngineDX12::OnWindowSizeChanged(int width, int height)
    {
        if (mDeviceResources->GetWindow() != nullptr)
        {
            if (!mDeviceResources->WindowSizeChanged(width, height))
                return;

            CreateWindowSizeDependentResources();

            // TODO: game window is being resized
        }
    }

    /// get fullscreen size
    void EngineDX12::GetFullscreenSize(int &width, int &height) const noexcept
    {
        width = GetSystemMetrics(SM_CXSCREEN);
        height = GetSystemMetrics(SM_CYSCREEN);
    }
#pragma endregion

    /// post event
    void EngineDX12::PostEvent(EventUniquePtr event)
    {
        Hash eventType = event->Type();
        if (eventType == EngineWindows::Activated)
        {
            OnActivated();
        }
        else if (eventType == EngineWindows::Deactivated)
        {
            OnDeactivated();
        }
        else if (eventType == EngineWindows::Suspending)
        {
            OnSuspending();
        }
        else if (eventType == EngineWindows::Resuming)
        {
            OnResuming();
        }
        else if (eventType == EngineWindows::WindowMoved)
        {
            OnWindowMoved();
        }
        if (eventType == EngineWindows::DisplayChanged)
        {
            OnDisplayChange();
        }
        else if (eventType == EngineWindows::WindowSizeChanged::Type())
        {
            auto &windowSizeChangedEvent = static_cast<EngineWindows::WindowSizeChanged &>(*event);
            OnWindowSizeChanged(windowSizeChangedEvent.mWidth, windowSizeChangedEvent.mHeight);
        }
    }

    /// post render command
    void EngineDX12::PostRenderCommand(RenderCommandUniquePtr renderCommand)
    {
        mRenderCommands.push_back(std::move(renderCommand));
    }

    /// create a texture
    Id::Type EngineDX12::CreateTexture(const TexturePtr &texture, int width, int height)
    {
        TextureData textureData;
        textureData.mTexture = texture;
        textureData.mWidth = width;
        textureData.mHeight = height;
        const Id::Type texId = mTextures.Add(std::move(textureData));
        mNewTextures.push_back(texId);
        return texId;
    }

    /// release a texture
    void EngineDX12::ReleaseTexture(Id::Type texId)
    {
        // a texture released before its device objects were built has nothing to keep
        TextureData textureData;
        if (mTextures.Remove(texId, textureData) && (textureData.mResource || (textureData.mIndex != DynamicDescriptorHeap::InvalidIndex)))
        {
            ReleasedResource released;
            released.mResource = std::move(textureData.mResource);
            released.mIndex = textureData.mIndex;
            ReleaseLater(std::move(released));
        }
    }

    /// create a shader
    Id::Type EngineDX12::CreateShader(const ShaderPtr &shader)
    {
        ShaderData shaderData;
        shaderData.mShader = shader;
        const Id::Type shaderId = mShaders.Add(std::move(shaderData));
        mNewShaders.push_back(shaderId);
        return shaderId;
    }

    /// release a shader
    void EngineDX12::ReleaseShader(Id::Type shaderId)
    {
        // a shader released before its device objects were built has nothing to keep
        ShaderData shaderData;
        if (mShaders.Remove(shaderId, shaderData) && shaderData.mEffect)
        {
            ReleasedResource released;
            released.mEffect = std::move(shaderData.mEffect);
            ReleaseLater(std::move(released));
        }
    }

    /// create a mesh
    Id::Type EngineDX12::CreateMesh(const MeshPtr &mesh)
    {
        MeshData meshData;
        meshData.mMesh = mesh;
        const Id::Type meshId = mMeshes.Add(std::move(meshData));
        mNewMeshes.push_back(meshId);
        return meshId;
    }

    /// release a mesh
    void EngineDX12::ReleaseMesh(Id::Type meshId)
    {
        // a mesh released before its device objects were built has nothing to keep
        MeshData meshData;
        if (mMeshes.Remove(meshId, meshData) && meshData.mShape)
        {
            ReleasedResource released;
            released.mShape = std::move(meshData.mShape);
            ReleaseLater(std::move(released));
        }
    }

    /// set render texture size
    void EngineDX12::SetRenderTextureSize(Id::Type texId, Math::Int2 size)
    {
        //FIXME TESTING ONLY
        // prevent zero sized textures when window is collapsed
        if (size.x > 0 && size.y > 0 &&  (mSceneWidth != size.x || mSceneHeight != size.y))
        {
            mSceneWidth = size.x;
            mSceneHeight = size.y;
            mSceneNeedsResize = true;
        }
        //FIXME TESTING ONLY
    }

    /// get render texture id
    qword EngineDX12::GetRenderTextureHandle(Id::Type texId)
    {
        //FIXME TESTING ONLY
        if (texId == 0)
        {
            return (qword)mResourceDescriptors->GetGpuHandle(mSceneSRVIndex).ptr;
        }
        else
        {
            return (qword)mResourceDescriptors->GetGpuHandle(mSceneDSVIndex).ptr;
        }
        //FIXME TESTING ONLY
        return (qword)nullptr;
    }

#pragma region Direct3D Resources
    void EngineDX12::CreateNewDeviceDependentResources()
    {
        auto device = mDeviceResources->GetD3DDevice();

        // a handle released since it was queued is not found, and is skipped
        for (Id::Type meshId : mNewMeshes)
        {
            if (MeshData *meshData = mMeshes.Find(meshId))
            {
                meshData->mShape = GeometricPrimitive::CreateSphere();
            }
        }

        ResourceUploadBatch resourceUpload(device);

        resourceUpload.Begin();

        // load textures
        for (Id::Type texId : mNewTextures)
        {
            TextureData *textureData = mTextures.Find(texId);
            if (!textureData)
            {
                continue;
            }

            static constexpr int ddsPrefix = sizeof(DWORD) + sizeof(DDS_HEADER);
            static constexpr int elements = 4;
            static constexpr int BPElem = 8;

            // a texture with a size the device can not create is not created, it stays in the table and is skipped when drawing
            if ((textureData->mWidth <= 0) || (textureData->mHeight <= 0) ||
                (textureData->mWidth > D3D12_REQ_TEXTURE2D_U_OR_V_DIMENSION) || (textureData->mHeight > D3D12_REQ_TEXTURE2D_U_OR_V_DIMENSION))
            {
                DebugLog::Error("Unable to create a texture of {} x {}", textureData->mWidth, textureData->mHeight);
                continue;
            }

            // a texture that gets no descriptor (the heap is full) is not created either, it stays in the table and is skipped when drawing
            textureData->mIndex = mResourceDescriptors->Allocate();
            if (textureData->mIndex == DynamicDescriptorHeap::InvalidIndex)
            {
                continue;
            }

            int width = textureData->mWidth;
            int height = textureData->mHeight;
            int surfacePitch = (width * elements * BPElem + (BPElem - 1)) / BPElem;

            std::vector<byte> ddsTexture(ddsPrefix + width * height * elements);
            *((DWORD *)ddsTexture.data()) = DDS_MAGIC;
            DDS_HEADER *header = (DDS_HEADER *)(ddsTexture.data() + sizeof(DWORD));

            memset(header, 0, sizeof(DDS_HEADER));
            header->size = sizeof(DDS_HEADER);
            header->flags = DDS_HEADER_FLAGS_TEXTURE | DDS_HEADER_FLAGS_PITCH | DDS_HEADER_FLAGS_MIPMAP;
            header->height = height;
            header->width = width;
            header->pitchOrLinearSize = surfacePitch;
            header->mipMapCount = 1;
            header->ddspf = DDSPF_A8B8G8R8;
            header->caps = DDS_SURFACE_FLAGS_TEXTURE;

            // create texture
            if (auto textureLock = textureData->mTexture.lock())
            {
                // the texture keeps its data (see ReloadsTextureData), so a texture rebuilt after a lost device still has it
                UniqueByteArray pixels = textureLock->PopTextureData();
                int textureDataPitch = width * elements;
                if (pixels.size() == static_cast<size_t>(textureDataPitch) * static_cast<size_t>(height))
                {
                    for (int y = 0; y < height; ++y)
                    {
                        memcpy(ddsTexture.data() + ddsPrefix + y * surfacePitch, pixels.data() + y * textureDataPitch, textureDataPitch);
                    }
                }
            }
            if (FAILED(CreateDDSTextureFromMemory(device, resourceUpload, ddsTexture.data(), ddsTexture.size(), textureData->mResource.ReleaseAndGetAddressOf(), true)))
            {
                // same as a texture without a descriptor, a lost device is found when the frame is presented
                DebugLog::Error("Unable to create a texture of {} x {}", width, height);
                textureData->mResource.Reset();
                mResourceDescriptors->Free(textureData->mIndex);
                textureData->mIndex = DynamicDescriptorHeap::InvalidIndex;
                continue;
            }

            CreateShaderResourceView(device, textureData->mResource.Get(), mResourceDescriptors->GetCpuHandle(textureData->mIndex));
        }

        for (Id::Type meshId : mNewMeshes)
        {
            if (MeshData *meshData = mMeshes.Find(meshId))
            {
                meshData->mShape->LoadStaticBuffers(device, resourceUpload);
            }
        }

        auto uploadResourcesFinished = resourceUpload.End(
            mDeviceResources->GetCommandQueue());

        uploadResourcesFinished.wait();

        // NOTE: The pipeline state must match the render target format!
        // we are now rendering to our custom scene texture (mSceneRenderTarget),
        // which matches the BackBufferFormat
        RenderTargetState rtState(mDeviceResources->GetBackBufferFormat(),
            mDeviceResources->GetDepthBufferFormat());

        EffectPipelineStateDescription pd(
            &GeometricPrimitive::VertexType::InputLayout,
            CommonStates::Opaque,
            CommonStates::DepthDefault,
            CommonStates::CullNone,
            rtState);

        for (Id::Type shaderId : mNewShaders)
        {
            ShaderData *shaderData = mShaders.Find(shaderId);
            if (!shaderData)
            {
                continue;
            }

            //shaderData->mEffect = std::make_unique<BasicEffect>(device, EffectFlags::Lighting, pd);
            //shaderData->mEffect = std::make_unique<BasicEffect>(device, EffectFlags::Lighting | EffectFlags::Texture, pd);

            if (auto shaderPtr = shaderData->mShader.lock())
            {
                bool nIsSimpleDiffuse = shaderPtr->Name() == "Simple/Diffuse"; //@REVIEW@ FIXME: detected shader
            }

            shaderData->mEffect = std::make_unique<BasicEffect>(device, EffectFlags::PerPixelLighting | EffectFlags::Texture, pd);
            BasicEffect *basicEffect = static_cast<BasicEffect *>(shaderData->mEffect.get());
            basicEffect->EnableDefaultLighting();
            //basicEffect->SetLightEnabled(0, true);
            //basicEffect->SetLightDiffuseColor(0, Colors::White);
            //basicEffect->SetLightDirection(0, -Vector3::UnitZ);
        }

        mNewMeshes.clear();
        mNewTextures.clear();
        mNewShaders.clear();
    }

    void EngineDX12::CreateNewWindowSizeDependentResources()
    {
        // apply the camera matrices to the effect of every shader
        mShaders.ForEach([this](Id::Type, ShaderData &shaderData)
        {
            if (shaderData.mEffect)
            {
                BasicEffect *basicEffect = static_cast<BasicEffect *>(shaderData.mEffect.get());
                basicEffect->SetView(mView);
                basicEffect->SetProjection(mProj);
            }
        });
    }

    /// these are the resources that depend on the device.
    void EngineDX12::CreateDeviceDependentResources()
    {
        auto device = mDeviceResources->GetD3DDevice();

        // check shader model 6 support
        D3D12_FEATURE_DATA_SHADER_MODEL shaderModel = { D3D_SHADER_MODEL_6_0 };
        if (FAILED(device->CheckFeatureSupport(D3D12_FEATURE_SHADER_MODEL, &shaderModel, sizeof(shaderModel)))
            || (shaderModel.HighestShaderModel < D3D_SHADER_MODEL_6_0))
        {
#ifdef _DEBUG
            DebugLog::Error("Shader Model 6.0 is not supported!");
#endif
            throw std::runtime_error("Shader Model 6.0 is not supported!");
        }

        // TODO: initialize device dependent objects here (independent of window size)
        mGraphicsMemory = std::make_unique<GraphicsMemory>(device);

        mStates = std::make_unique<CommonStates>(device);

        mResourceDescriptors = std::make_unique<DynamicDescriptorHeap>(device, 256, cReservedDescriptors);

        // create descriptor heap for scene render target (RTV)
        D3D12_DESCRIPTOR_HEAP_DESC rtvHeapDesc = {};
        rtvHeapDesc.NumDescriptors = 1;
        rtvHeapDesc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV;
        rtvHeapDesc.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_NONE;
        ThrowIfFailed(device->CreateDescriptorHeap(&rtvHeapDesc, IID_PPV_ARGS(mSceneRTVHeap.ReleaseAndGetAddressOf())));
        mSceneState = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;

        // create descriptor heap for depth stencil target (DSV)
        D3D12_DESCRIPTOR_HEAP_DESC dsvHeapDesc = {};
        dsvHeapDesc.NumDescriptors = 1;
        dsvHeapDesc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_DSV;
        dsvHeapDesc.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_NONE;
        ThrowIfFailed(device->CreateDescriptorHeap(&dsvHeapDesc, IID_PPV_ARGS(mSceneDSVHeap.ReleaseAndGetAddressOf())));
        mSceneDepthState = D3D12_RESOURCE_STATE_DEPTH_WRITE;

        CreateNewDeviceDependentResources();
    }

    /// allocate all memory resources that change on a window SizeChanged event
    void EngineDX12::CreateWindowSizeDependentResources()
    {
        RECT size;
        // TODO: initialize windows-size dependent objects here
#ifdef EDITOR
        // Override size for Editor Mode
        if (mSceneWidth > 0 || mSceneHeight > 0)
        {
            size.left = 0;
            size.right = mSceneWidth;
            size.top = 0;
            size.bottom = mSceneHeight;
        }
        else
        {
            size = mDeviceResources->GetOutputSize();
            size.left = 0;
            size.right = size.right - size.left;
            size.top = 0;
            size.bottom = size.bottom - size.top;
        }
#else
        size = mDeviceResources->GetOutputSize();
#endif

        // the view and the projection are set from the camera when the frame is drawn
        mAspect = (size.bottom > 0) ? float(size.right) / float(size.bottom) : 1.f;

#ifdef EDITOR
        // create/resize scene render target texture

        // release previous resource
        mSceneRenderTarget.Reset();
        mSceneDepthStencil.Reset();

        // Ensure SRV descriptor is allocated
        if (mSceneSRVIndex == DynamicDescriptorHeap::InvalidIndex)
        {
            mSceneSRVIndex = mResourceDescriptors->Allocate(true);
            L_CHECK_MSG(mSceneSRVIndex != DynamicDescriptorHeap::InvalidIndex, "No descriptor left for the scene render target");
        }

        // Ensure DSV descriptor is allocated
        if (mSceneDSVIndex == DynamicDescriptorHeap::InvalidIndex)
        {
            mSceneDSVIndex = mResourceDescriptors->Allocate(true);
            L_CHECK_MSG(mSceneDSVIndex != DynamicDescriptorHeap::InvalidIndex, "No descriptor left for the scene depth stencil");
        }

        // define render target desc
        D3D12_RESOURCE_DESC rtDesc = {};
        rtDesc.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
        rtDesc.Alignment = 0;
        rtDesc.Width = size.right;
        rtDesc.Height = size.bottom;
        rtDesc.DepthOrArraySize = 1;
        rtDesc.MipLevels = 1;
        rtDesc.Format = mDeviceResources->GetBackBufferFormat(); // Matches SwapChain
        rtDesc.SampleDesc.Count = 1;
        rtDesc.SampleDesc.Quality = 0;
        rtDesc.Layout = D3D12_TEXTURE_LAYOUT_UNKNOWN;
        rtDesc.Flags = D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET;

        // define depth stencil desc
        D3D12_RESOURCE_DESC dsDesc = {};
        dsDesc.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
        dsDesc.Alignment = 0;
        dsDesc.Width = size.right;
        dsDesc.Height = size.bottom;
        dsDesc.DepthOrArraySize = 1;
        dsDesc.MipLevels = 1;
        dsDesc.Format = DXGI_FORMAT_R32_TYPELESS;
        dsDesc.SampleDesc.Count = 1;
        dsDesc.SampleDesc.Quality = 0;
        dsDesc.Layout = D3D12_TEXTURE_LAYOUT_UNKNOWN;
        dsDesc.Flags = D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL;

        // define optimized clear value, the background color the frames are cleared with
        mSceneClearColor = mBackgroundColor;
        D3D12_CLEAR_VALUE rtClearValue = {};
        rtClearValue.Format = mDeviceResources->GetBackBufferFormat();
        memcpy(rtClearValue.Color, &mSceneClearColor, sizeof(float) * 4);
        D3D12_CLEAR_VALUE dsClearValue = {};
        dsClearValue.Format = DXGI_FORMAT_D32_FLOAT;
        dsClearValue.DepthStencil.Depth = 1.0f;
        dsClearValue.DepthStencil.Stencil = 0;

        // create committed resource
        D3D12_HEAP_PROPERTIES heapProps = {};
        heapProps.Type = D3D12_HEAP_TYPE_DEFAULT;
        heapProps.CPUPageProperty = D3D12_CPU_PAGE_PROPERTY_UNKNOWN;
        heapProps.MemoryPoolPreference = D3D12_MEMORY_POOL_UNKNOWN;
        heapProps.CreationNodeMask = 1;
        heapProps.VisibleNodeMask = 1;

        auto device = mDeviceResources->GetD3DDevice();

        // start in SRV state so it is ready for ImGui in first frame (or transitioned before draw)
        ThrowIfFailed(device->CreateCommittedResource(
            &heapProps,
            D3D12_HEAP_FLAG_NONE,
            &rtDesc,
            D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE,
            &rtClearValue,
            IID_PPV_ARGS(mSceneRenderTarget.ReleaseAndGetAddressOf())
        ));
        mSceneRenderTarget->SetName(L"SceneRenderTarget");
        mSceneState = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
        ThrowIfFailed(device->CreateCommittedResource(
            &heapProps,
            D3D12_HEAP_FLAG_NONE,
            &dsDesc,
            D3D12_RESOURCE_STATE_DEPTH_WRITE,
            &dsClearValue,
            IID_PPV_ARGS(mSceneDepthStencil.ReleaseAndGetAddressOf())
        ));
        mSceneDepthStencil->SetName(L"SceneDepthStencil");
        mSceneDepthState = D3D12_RESOURCE_STATE_DEPTH_WRITE;

        // create RTV in our custom heap
        device->CreateRenderTargetView(mSceneRenderTarget.Get(), nullptr, mSceneRTVHeap->GetCPUDescriptorHandleForHeapStart());

        // create SRV in the main descriptor heap (for ImGui/Shaders)
        // the view gives an alpha of one whatever was rendered: the Scene panel shows the scene as it is and blends nothing,
        // like the back buffer of a game build, that ignores the alpha
        D3D12_SHADER_RESOURCE_VIEW_DESC sceneSrvDesc = {};
        sceneSrvDesc.Shader4ComponentMapping = D3D12_ENCODE_SHADER_4_COMPONENT_MAPPING(
            D3D12_SHADER_COMPONENT_MAPPING_FROM_MEMORY_COMPONENT_0, D3D12_SHADER_COMPONENT_MAPPING_FROM_MEMORY_COMPONENT_1,
            D3D12_SHADER_COMPONENT_MAPPING_FROM_MEMORY_COMPONENT_2, D3D12_SHADER_COMPONENT_MAPPING_FORCE_VALUE_1);
        sceneSrvDesc.Format = rtDesc.Format;
        sceneSrvDesc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
        sceneSrvDesc.Texture2D.MipLevels = 1;
        device->CreateShaderResourceView(mSceneRenderTarget.Get(), &sceneSrvDesc, mResourceDescriptors->GetCpuHandle(mSceneSRVIndex));

        // create DSV in our custom heap
        D3D12_DEPTH_STENCIL_VIEW_DESC dsvDesc = {};
        dsvDesc.Format = DXGI_FORMAT_D32_FLOAT; // Cast to Depth
        dsvDesc.ViewDimension = D3D12_DSV_DIMENSION_TEXTURE2D;
        device->CreateDepthStencilView(mSceneDepthStencil.Get(), &dsvDesc, mSceneDSVHeap->GetCPUDescriptorHandleForHeapStart());

        // create DSV in the main descriptor heap (for ImGui/Shaders)
        D3D12_SHADER_RESOURCE_VIEW_DESC srvDesc = {};
        srvDesc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
        srvDesc.Format = DXGI_FORMAT_R32_FLOAT; // Cast to Float for the shader
        srvDesc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
        srvDesc.Texture2D.MipLevels = 1;
        device->CreateShaderResourceView(mSceneDepthStencil.Get(), &srvDesc, mResourceDescriptors->GetCpuHandle(mSceneDSVIndex));
#endif

        CreateNewWindowSizeDependentResources();
    }

    void EngineDX12::OnDeviceLost()
    {
        // nothing released is still in use, free it while the objects it depends on are alive
        CleanupResources(true);

#ifdef EDITOR
        // the ImGui renderer holds objects of the lost device and descriptors of the heap destroyed below,
        // shutting it down also clears the platform data of the main viewport, so the platform backend goes with it
        if (mInitialized)
        {
            ImGui_ImplDX12_Shutdown();
            ImGui_ImplWin32_Shutdown();
        }
#endif

        if (mSceneSRVIndex != DynamicDescriptorHeap::InvalidIndex)
        {
            mResourceDescriptors->Free(mSceneSRVIndex);
            mSceneSRVIndex = DynamicDescriptorHeap::InvalidIndex;
        }
        if (mSceneDSVIndex != DynamicDescriptorHeap::InvalidIndex)
        {
            mResourceDescriptors->Free(mSceneDSVIndex);
            mSceneDSVIndex = DynamicDescriptorHeap::InvalidIndex;
        }
        mSceneRenderTarget.Reset();
        mSceneDepthStencil.Reset();
        mSceneRTVHeap.Reset();
        mSceneDSVHeap.Reset();

        // every mesh, shader and texture is queued again, the restored device builds them like new ones
        mNewMeshes.clear();
        mNewShaders.clear();
        mNewTextures.clear();
        mTextures.ForEach([this](Id::Type texId, TextureData &textureData)
        {
            textureData.mResource.Reset();
            textureData.mIndex = DynamicDescriptorHeap::InvalidIndex;
            mNewTextures.push_back(texId);
        });
        mShaders.ForEach([this](Id::Type shaderId, ShaderData &shaderData)
        {
            shaderData.mEffect.reset();
            mNewShaders.push_back(shaderId);
        });
        mMeshes.ForEach([this](Id::Type meshId, MeshData &meshData)
        {
            meshData.mShape.reset();
            mNewMeshes.push_back(meshId);
        });
        mResourceDescriptors.reset();
        mStates.reset();
        mGraphicsMemory.reset();
    }

    void EngineDX12::OnDeviceRestored()
    {
        CreateDeviceDependentResources();
        CreateWindowSizeDependentResources();

#ifdef EDITOR
        if (mInitialized)
        {
            ImGui_ImplWin32_Init(EngineWindows::GetWindow());
            InitializeImGuiRenderer();
            ImGui_ImplDX12_CreateDeviceObjects();
        }
#endif
    }
#pragma endregion
}

/// create a smart pointer version of the engine, dx12 version
EnginePtr Lumen::Windows::CreateEngine(const ApplicationPtr &application)
{
    return Engine::MakePtr(new Lumen::Windows::NT10::EngineDX12(), application);
}
