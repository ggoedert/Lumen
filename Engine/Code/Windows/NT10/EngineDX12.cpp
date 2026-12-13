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
#include "lDrawLines.h"
#include "lDrawSprites.h"
#include "lSetCamera.h"
#include "lSetLight.h"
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
#include <algorithm>
#include <cmath>
#include <deque>
#include <limits>
#include <map>
#include <tuple>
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

#ifdef EDITOR
        /// create a render view
        Id::Type CreateRenderView() override;

        /// release a render view
        void ReleaseRenderView(Id::Type viewId) override;

        /// set the size a render view is shown with, a view is drawn only in the frames that set it
        void SetRenderViewSize(Id::Type viewId, Math::Int2 size) override;

        /// get the size a render view is shown with, zero while it was never shown
        Math::Int2 GetRenderViewSize(Id::Type viewId) const override;

        /// get the handle the UI shows a render view with, its color, zero while the view has nothing to show
        qword GetRenderViewHandle(Id::Type viewId) override;
#endif

    private:
        void Render();

        /// draw the posted primitives, then the lines posted for the view, into a target of a size, from a camera, and without one from a default view
        void DrawScene(ID3D12GraphicsCommandList *commandList, Id::Type viewId, const SetCamera *camera, D3D12_CPU_DESCRIPTOR_HANDLE rtv,
            D3D12_CPU_DESCRIPTOR_HANDLE dsv, int width, int height);

        void CreateNewDeviceDependentResources();
        void CreateDeviceDependentResources();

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

        /// effect and batch of the posted lines, the depth of the scene hides them, and they are not clipped by the far plane
        std::unique_ptr<BasicEffect> mLineEffect;
        std::unique_ptr<PrimitiveBatch<VertexPositionColor>> mLineBatch;

        /// effect of the hidden parts of the posted lines, with the opposite depth test: drawn only where the scene is in front of them
        std::unique_ptr<BasicEffect> mHiddenLineEffect;

        /// batches of the posted sprites, of their visible parts and of their hidden parts, with the depth tests and the blending of the lines
        std::unique_ptr<SpriteBatch> mSpriteBatch;
        std::unique_ptr<SpriteBatch> mHiddenSpriteBatch;

        /// descriptors kept for the render views and the editor UI, textures can not use them (a game build has neither)
#ifdef EDITOR
        static constexpr int cReservedDescriptors = 32;
#else
        static constexpr int cReservedDescriptors = 0;
#endif

        /// light every surface gets, from no direction, the faint blue of the light rig of DirectXTK, a scene without lights is dark but not black
        static constexpr Math::Vector3 cAmbientLight = Math::Vector3(0.05333332f, 0.09882354f, 0.1819608f);

        /// how much light a surface that is no metal reflects as its highlight, the 4% of glTF's dielectrics
        static constexpr float cDielectricSpecular = 0.04f;

        std::unique_ptr<DynamicDescriptorHeap> mResourceDescriptors;

        /// 1 × 1 white texture a primitive is drawn with when its material has no texture, made with the device
        Microsoft::WRL::ComPtr<ID3D12Resource> mWhiteTexture;

        /// descriptor of the white texture
        DynamicDescriptorHeap::IndexType mWhiteTextureIndex = DynamicDescriptorHeap::InvalidIndex;

#ifdef EDITOR
        /// render view, a target the scene is drawn into for a panel of the editor to show (Scene -> Texture)
        struct RenderView
        {
            /// size the view is shown with
            int mWidth = 0;
            int mHeight = 0;

            /// the size changed or the device was lost, the target is created again before it is drawn
            bool mNeedsResize = true;

            /// the view is shown in the frame, so it is drawn
            bool mShown = false;

            Microsoft::WRL::ComPtr<ID3D12Resource> mRenderTarget;
            Microsoft::WRL::ComPtr<ID3D12Resource> mDepthStencil;
            Microsoft::WRL::ComPtr<ID3D12DescriptorHeap> mRTVHeap;
            Microsoft::WRL::ComPtr<ID3D12DescriptorHeap> mDSVHeap;
            DynamicDescriptorHeap::IndexType mSRVIndex = DynamicDescriptorHeap::InvalidIndex;
            D3D12_RESOURCE_STATES mState = D3D12_RESOURCE_STATE_COMMON;

            /// color the target was created with, its optimized clear value
            SimpleMath::Color mClearColor;
        };

        /// render views by id, the view of the game is always there
        std::map<Id::Type, RenderView> mViews;

        /// id of the next render view
        Id::Type mNextViewId = Engine::cGameView + 1;

        /// create the target of a render view, with its size and its clear color, false when the device has nothing left for it
        bool CreateRenderViewResources(RenderView &renderView);

        /// release the target of a render view, the GPU must be done with it
        void ReleaseRenderViewResources(RenderView &renderView);
#endif

        /// mesh, with the vertex and index buffers built for it on the device and the index ranges of its sub-meshes
        struct MeshData
        {
            /// mesh, its data is read when the buffers are built
            MeshWeakPtr mMesh;

            /// vertices, VertexPositionNormalTexture made from the channels of the mesh, empty until it is built
            Microsoft::WRL::ComPtr<ID3D12Resource> mVertexBuffer;

            /// indices, 32 bits each
            Microsoft::WRL::ComPtr<ID3D12Resource> mIndexBuffer;

            /// view of the vertices
            D3D12_VERTEX_BUFFER_VIEW mVertexView = {};

            /// view of the indices
            D3D12_INDEX_BUFFER_VIEW mIndexView = {};

            /// first index and number of indices of each sub-mesh
            std::vector<std::pair<uint32_t, uint32_t>> mSubMeshes;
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
            Microsoft::WRL::ComPtr<ID3D12Resource> mVertexBuffer;
            Microsoft::WRL::ComPtr<ID3D12Resource> mIndexBuffer;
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

#ifdef EDITOR
        // the view of the game, the Game panel sets the size it is shown with
        mViews[Engine::cGameView];
#endif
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
        const int width = settings.mWidth;
        const int height = settings.mHeight;
#else
        RECT rc;
        GetClientRect(window, &rc);
        OnWindowSizeChanged(rc.right - rc.left, rc.bottom - rc.top);
        const int width = rc.right - rc.left;
        const int height = rc.bottom - rc.top;
#endif
        mDeviceResources->SetWindow(window, width, height);

        mDeviceResources->CreateDeviceResources();
        CreateDeviceDependentResources();

        mDeviceResources->CreateWindowSizeDependentResources();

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
        Windows::InputHookImGuiWindows();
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
        // the gamepads stop vibrating and the cursor is released
        Windows::InputShutdown();

        mDeviceResources->WaitForGpu();

        CleanupResources(true);

#ifdef EDITOR
        // Shutdown ImGui first
        ImGui_ImplDX12_Shutdown();
        ImGui_ImplWin32_Shutdown();
        ImGui::DestroyContext();

        // the GPU is idle, the targets of the render views are in no use
        for (auto &[viewId, renderView] : mViews)
        {
            ReleaseRenderViewResources(renderView);
        }
#endif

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
    /// color a view is cleared with: the background color of its camera, a default color without a camera
    static Color GetClearColor(const SetCamera *camera)
    {
        return camera ? Color(camera->mBackgroundColor.x, camera->mBackgroundColor.y, camera->mBackgroundColor.z, camera->mBackgroundColor.w) :
            Color(Colors::CornflowerBlue.v);
    }

    /// draws the frame
    void EngineDX12::Render()
    {
        // don't try to render anything before the first Update
        if (mTimer.GetFrameCount() == 0)
        {
            return;
        }

        // a view is drawn from the first camera posted for it in the frame
        std::map<Id::Type, const SetCamera *> cameras;
        for (auto &cmd : mRenderCommands)
        {
            if (cmd->Type() == SetCamera::Type())
            {
                auto &camera = static_cast<const SetCamera &>(*cmd);
                cameras.try_emplace(camera.mViewId, &camera);
            }
        }
        const auto findCamera = [&cameras](Id::Type viewId) -> const SetCamera *
        {
            auto found = cameras.find(viewId);
            return (found != cameras.end()) ? found->second : nullptr;
        };

#ifdef EDITOR
        // the views to draw are the ones shown in the frame that have a camera, the view of the game is also drawn without one
        std::vector<std::tuple<Id::Type, RenderView *, const SetCamera *>> draws;
        bool gpuIdle = false;
        for (auto &[viewId, renderView] : mViews)
        {
            const bool shown = renderView.mShown;
            renderView.mShown = false;
            const SetCamera *camera = findCamera(viewId);
            if (!shown || (!camera && (viewId != Engine::cGameView)))
            {
                continue;
            }

            // a target only clears fast with the color it was created with, so it is created again when the color changes, like when
            // its size does, a frame that sets the same color again changes nothing
            const Color clearColor = GetClearColor(camera);
            if (renderView.mNeedsResize || (clearColor != renderView.mClearColor))
            {
                if (!gpuIdle)
                {
                    mDeviceResources->WaitForGpu(); // Critical: don't delete resources in use
                    gpuIdle = true;
                }
                renderView.mNeedsResize = false;
                renderView.mClearColor = clearColor;
                CreateRenderViewResources(renderView);
            }
            if (renderView.mRenderTarget)
            {
                draws.emplace_back(viewId, &renderView, camera);
            }
        }

        // the editor draws sprites from the textures of the UI (the glyphs of its font) in the views, the glyphs the UI made in this frame
        // are uploaded now, before the views are drawn, and not when the UI is drawn after them, the upload waits for the GPU and the UI
        // then finds them up to date, a texture to destroy is left to the UI
        for (ImTextureData *texture : ImGui::GetPlatformIO().Textures)
        {
            if ((texture->Status == ImTextureStatus_WantCreate) || (texture->Status == ImTextureStatus_WantUpdates))
            {
                ImGui_ImplDX12_UpdateTexture(texture);
            }
        }
#endif

        // prepare the command list to render a new frame
        mDeviceResources->Prepare();
        auto commandList = mDeviceResources->GetCommandList();

        ID3D12DescriptorHeap *heaps[] = { mResourceDescriptors->Heap(), mStates->Heap() };
        commandList->SetDescriptorHeaps(static_cast<UINT>(std::size(heaps)), heaps);

        // =================================================================================
        // PASS 1: Render 3D Scene, to the texture of every view (editor) or to the back buffer
        // this may be expanded for post effects later like Bloom, Motion Blur, or SSAO, with the use of multiple render targets/ping pong render targets
        // =================================================================================
        PIXBeginEvent(commandList, PIX_COLOR_DEFAULT, L"Render Scene");
        {
#ifdef EDITOR
            // render to the texture of each view so ImGui can display it in a window
            for (auto &[viewId, renderView, camera] : draws)
            {
                // transition Color Target to RENDER_TARGET
                TransitionResource(commandList, renderView->mRenderTarget.Get(), renderView->mState, D3D12_RESOURCE_STATE_RENDER_TARGET);
                renderView->mState = D3D12_RESOURCE_STATE_RENDER_TARGET;

                // the depth target stays in DEPTH_WRITE, nothing else reads it
                DrawScene(commandList, viewId, camera, renderView->mRTVHeap->GetCPUDescriptorHandleForHeapStart(),
                    renderView->mDSVHeap->GetCPUDescriptorHandleForHeapStart(), renderView->mWidth, renderView->mHeight);

                // transition the color to SRV so ImGui can read it
                TransitionResource(commandList, renderView->mRenderTarget.Get(), renderView->mState, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
                renderView->mState = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
            }
#else
            // render the view of the game directly to the screen's backbuffer, DeviceResources::Prepare made it a render target
            const RECT outputSize = mDeviceResources->GetOutputSize();
            DrawScene(commandList, Engine::cGameView, findCamera(Engine::cGameView), mDeviceResources->GetRenderTargetView(),
                mDeviceResources->GetDepthStencilView(), outputSize.right - outputSize.left, outputSize.bottom - outputSize.top);
#endif
            mRenderCommands.clear();
        }
        PIXEndEvent(commandList);

#ifdef EDITOR
        // =================================================================================
        // PASS 2: Render UI / Composite to Back Buffer
        // =================================================================================
        PIXBeginEvent(commandList, PIX_COLOR_DEFAULT, L"Render UI");
        {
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

    /// draw the posted primitives, then the lines posted for the view, into a target of a size, from a camera, and without one from a default view
    void EngineDX12::DrawScene(ID3D12GraphicsCommandList *commandList, Id::Type viewId, const SetCamera *camera, D3D12_CPU_DESCRIPTOR_HANDLE rtv,
        D3D12_CPU_DESCRIPTOR_HANDLE dsv, int width, int height)
    {
        // the view is the inverse of the camera world matrix, a camera looks along its z axis, so the projection is left handed
        const float aspect = (height > 0) ? float(width) / float(height) : 1.f;
        Matrix view = Matrix::CreateLookAt(Vector3(0.f, 1.f, -2.f), Vector3::Zero, Vector3::UnitY);
        Matrix proj = Matrix::CreatePerspectiveFieldOfView(XM_PI / 4.f, aspect, 0.1f, 10.f);
        if (camera)
        {
            view = Matrix(*camera->mWorld).Invert();
            if (camera->mOrthographicSize > 0.f)
            {
                // orthographic, the size is half the height of the view in the world
                const float viewHeight = camera->mOrthographicSize * 2.f;
                proj = XMMatrixOrthographicLH(viewHeight * aspect, viewHeight, camera->mNearPlane, camera->mFarPlane);
            }
            else
            {
                proj = XMMatrixPerspectiveFovLH(XMConvertToRadians(camera->mFieldOfView), aspect, camera->mNearPlane, camera->mFarPlane);
            }
        }

        // the directional lights of the frame, the first ones posted, as many as the effect has; point and spot lights are not drawn yet
        const SetLight *lights[BasicEffect::MaxDirectionalLights] = {};
        int lightCount = 0;
        for (auto &cmd : mRenderCommands)
        {
            if ((cmd->Type() == SetLight::Type()) && (lightCount < BasicEffect::MaxDirectionalLights))
            {
                const SetLight &light = static_cast<const SetLight &>(*cmd);
                if (light.mKind == SetLight::Kind::Directional)
                {
                    lights[lightCount++] = &light;
                }
            }
        }

        // apply the camera matrices and the lights to the effect of every shader, the views of a frame share the effects; a light lights with its color times
        // its intensity, for its diffuse and its specular
        mShaders.ForEach([&view, &proj, &lights, lightCount](Id::Type, ShaderData &shaderData)
        {
            if (shaderData.mEffect)
            {
                BasicEffect *basicEffect = static_cast<BasicEffect *>(shaderData.mEffect.get());
                basicEffect->SetView(view);
                basicEffect->SetProjection(proj);
                for (int index = 0; index < BasicEffect::MaxDirectionalLights; index++)
                {
                    basicEffect->SetLightEnabled(index, index < lightCount);
                    if (index < lightCount)
                    {
                        const SetLight &light = *lights[index];
                        const XMVECTOR color = XMVectorSet(light.mColor.x * light.mIntensity, light.mColor.y * light.mIntensity, light.mColor.z * light.mIntensity, 0.f);
                        basicEffect->SetLightDirection(index, XMVectorSet(light.mDirection.x, light.mDirection.y, light.mDirection.z, 0.f));
                        basicEffect->SetLightDiffuseColor(index, color);
                        basicEffect->SetLightSpecularColor(index, color);
                    }
                }
            }
        });

        commandList->OMSetRenderTargets(1, &rtv, FALSE, &dsv);

        // clear
        commandList->ClearRenderTargetView(rtv, GetClearColor(camera), 0, nullptr);
        commandList->ClearDepthStencilView(dsv, D3D12_CLEAR_FLAG_DEPTH, 1.0f, 0, 0, nullptr);

        // set viewport/scissor
        const D3D12_VIEWPORT viewport = { 0.0f, 0.0f, static_cast<float>(width), static_cast<float>(height), 0.0f, 1.0f };
        const D3D12_RECT scissorRect = { 0, 0, static_cast<LONG>(width), static_cast<LONG>(height) };
        commandList->RSSetViewports(1, &viewport);
        commandList->RSSetScissorRects(1, &scissorRect);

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

                // nothing is drawn unless its mesh and shader are known and built, a handle released after the command was posted is not
                // found, a primitive without texture, or whose texture is not built (or got no descriptor when the heap was full), is drawn
                // with the white texture
                const DynamicDescriptorHeap::IndexType textureIndex = (textureData && (textureData->mIndex != DynamicDescriptorHeap::InvalidIndex)) ?
                    textureData->mIndex : mWhiteTextureIndex;
                // a sub-mesh past the ones of the mesh is not drawn
                const bool hasSubMesh = meshData && meshData->mVertexBuffer && (drawPrimitiveData.mSubMesh < meshData->mSubMeshes.size());
                if (hasSubMesh && shaderData && shaderData->mEffect && (textureIndex != DynamicDescriptorHeap::InvalidIndex))
                {
                    const auto [indexStart, indexCount] = meshData->mSubMeshes[drawPrimitiveData.mSubMesh];
                    BasicEffect *basicEffect = static_cast<BasicEffect *>(shaderData->mEffect.get());
                    basicEffect->SetTexture(mResourceDescriptors->GetGpuHandle(textureIndex), mStates->AnisotropicWrap());
                    basicEffect->SetDiffuseColor(XMVectorSet(drawPrimitiveData.mColor.x, drawPrimitiveData.mColor.y, drawPrimitiveData.mColor.z, 1.f));
                    basicEffect->SetEmissiveColor(XMVectorSet(drawPrimitiveData.mEmissive.x, drawPrimitiveData.mEmissive.y, drawPrimitiveData.mEmissive.z, 0.f));

                    // the highlight of the material: sharper the smoother it is (the Blinn-Phong power that matches the roughness), white for a
                    // dielectric and the base color for a metal, fading out as the surface gets rough
                    const float roughness = std::clamp(drawPrimitiveData.mRoughness, 0.f, 1.f);
                    const float metallic = std::clamp(drawPrimitiveData.mMetallic, 0.f, 1.f);
                    const float alpha = roughness * roughness;
                    const float power = std::clamp(2.f / (std::max)(alpha * alpha, 1e-4f) - 2.f, 1.f, 256.f);
                    const float strength = 1.f - roughness;
                    const auto specular = [metallic, strength](float base) { return (cDielectricSpecular + (base - cDielectricSpecular) * metallic) * strength; };
                    basicEffect->SetSpecularColor(XMVectorSet(specular(drawPrimitiveData.mColor.x), specular(drawPrimitiveData.mColor.y),
                        specular(drawPrimitiveData.mColor.z), 0.f));
                    basicEffect->SetSpecularPower(power);
                    basicEffect->SetWorld(world);
                    basicEffect->Apply(commandList);
                    commandList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
                    commandList->IASetVertexBuffers(0, 1, &meshData->mVertexView);
                    commandList->IASetIndexBuffer(&meshData->mIndexView);
                    commandList->DrawIndexedInstanced(indexCount, 1, indexStart, 0, 0);
                }
            }
        }

        // draw the lines of the view over the 3d objects, tested against the depth the objects wrote: the visible parts pass where nothing is
        // in front of them, the hidden parts with the opposite test, where an object is in front of them, so each pixel of a line is in one pass
        const auto drawLinePass = [&](BasicEffect &effect, bool hidden)
        {
            bool begun = false;
            for (auto &cmd : mRenderCommands)
            {
                if (cmd->Type() != DrawLines::Type())
                {
                    continue;
                }
                const auto &drawLines = static_cast<const DrawLines &>(*cmd);
                if ((drawLines.mViewId != viewId) || (drawLines.mPoints.size() < 2) || !(hidden ? drawLines.DrawsHidden() : drawLines.DrawsVisible()))
                {
                    continue;
                }
                if (!begun)
                {
                    effect.SetView(view);
                    effect.SetProjection(proj);
                    effect.Apply(commandList);
                    mLineBatch->Begin(commandList);
                    begun = true;
                }
                const Math::Vector4 &lineColor = hidden ? drawLines.mHiddenColor : drawLines.mColor;
                const XMFLOAT4 color(lineColor.x, lineColor.y, lineColor.z, lineColor.w);
                for (size_t point = 0; (point + 1) < drawLines.mPoints.size(); point += 2)
                {
                    const Math::Vector3 &from = drawLines.mPoints[point];
                    const Math::Vector3 &to = drawLines.mPoints[point + 1];
                    mLineBatch->DrawLine(VertexPositionColor(XMFLOAT3(from.x, from.y, from.z), color), VertexPositionColor(XMFLOAT3(to.x, to.y, to.z), color));
                }
            }
            if (begun)
            {
                mLineBatch->End();
            }
        };
        drawLinePass(*mLineEffect, false);
        drawLinePass(*mHiddenLineEffect, true);

        // draw the sprites of the view over the 3d objects and the lines, with the same depth tests: each sprite is at the depth of its
        // position, clamped like the lines, so a sprite past the far plane is behind every object, and it has a size in pixels
        const Matrix viewProjection = view * proj;
        const auto drawSpritePass = [&](SpriteBatch &batch, bool hidden)
        {
            bool begun = false;
            for (auto &cmd : mRenderCommands)
            {
                if (cmd->Type() != DrawSprites::Type())
                {
                    continue;
                }
                const auto &drawSprites = static_cast<const DrawSprites &>(*cmd);
                if ((drawSprites.mViewId != viewId) || (drawSprites.mTexture == 0) || (drawSprites.mTextureSize.x <= 0) || (drawSprites.mTextureSize.y <= 0) ||
                    !(hidden ? DrawsHidden(drawSprites.mMode) : DrawsVisible(drawSprites.mMode)))
                {
                    continue;
                }
                if (!begun)
                {
                    batch.SetViewport(viewport);
                    batch.Begin(commandList);
                    begun = true;
                }
                const D3D12_GPU_DESCRIPTOR_HANDLE texture = { drawSprites.mTexture };
                const XMUINT2 textureSize(static_cast<uint32_t>(drawSprites.mTextureSize.x), static_cast<uint32_t>(drawSprites.mTextureSize.y));
                for (const DrawSprites::Sprite &sprite : drawSprites.mSprites)
                {
                    // the position on the view, nothing is drawn of a sprite behind the camera
                    const Vector4 clip = Vector4::Transform(Vector4(sprite.mPosition.x, sprite.mPosition.y, sprite.mPosition.z, 1.f), viewProjection);
                    if (clip.w <= 0.f)
                    {
                        continue;
                    }
                    const float x = (clip.x / clip.w + 1.f) * 0.5f * static_cast<float>(width);
                    const float y = (1.f - clip.y / clip.w) * 0.5f * static_cast<float>(height);
                    const float depth = std::clamp(clip.z / clip.w, 0.f, 1.f);

                    // the rectangle of the texture, the glyphs of a font are at whole pixels of it, a rectangle of one point (a white pixel to
                    // fill the sprite with) is that pixel, and the scale that gives the sprite its size in pixels
                    RECT source = { std::lround(sprite.mUV.x * static_cast<float>(textureSize.x)), std::lround(sprite.mUV.y * static_cast<float>(textureSize.y)),
                        std::lround(sprite.mUV.z * static_cast<float>(textureSize.x)), std::lround(sprite.mUV.w * static_cast<float>(textureSize.y)) };
                    if (source.right <= source.left)
                    {
                        source.left = (std::min)(static_cast<LONG>(sprite.mUV.x * static_cast<float>(textureSize.x)), static_cast<LONG>(textureSize.x) - 1);
                        source.right = source.left + 1;
                    }
                    if (source.bottom <= source.top)
                    {
                        source.top = (std::min)(static_cast<LONG>(sprite.mUV.y * static_cast<float>(textureSize.y)), static_cast<LONG>(textureSize.y) - 1);
                        source.bottom = source.top + 1;
                    }
                    const float sourceWidth = static_cast<float>(source.right - source.left);
                    const float sourceHeight = static_cast<float>(source.bottom - source.top);
                    const XMFLOAT2 scale((sprite.mMax.x - sprite.mMin.x) / sourceWidth, (sprite.mMax.y - sprite.mMin.y) / sourceHeight);
                    const Math::Vector4 &spriteColor = hidden ? sprite.mHiddenColor : sprite.mColor;
                    batch.Draw(texture, textureSize, XMFLOAT2(x + sprite.mMin.x, y + sprite.mMin.y), &source,
                        XMVectorSet(spriteColor.x, spriteColor.y, spriteColor.z, spriteColor.w), 0.f, XMFLOAT2(0.f, 0.f), scale, SpriteEffects_None, depth);
                }
            }
            if (begun)
            {
                batch.End();
            }
        };
        drawSpritePass(*mSpriteBatch, false);
        drawSpritePass(*mHiddenSpriteBatch, true);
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
        if (mMeshes.Remove(meshId, meshData) && (meshData.mVertexBuffer || meshData.mIndexBuffer))
        {
            ReleasedResource released;
            released.mVertexBuffer = std::move(meshData.mVertexBuffer);
            released.mIndexBuffer = std::move(meshData.mIndexBuffer);
            ReleaseLater(std::move(released));
        }
    }

#ifdef EDITOR
    /// create a render view
    Id::Type EngineDX12::CreateRenderView()
    {
        // the target is created when the view is first drawn
        const Id::Type viewId = mNextViewId++;
        mViews[viewId];
        return viewId;
    }

    /// release a render view, the view of the game is never released
    void EngineDX12::ReleaseRenderView(Id::Type viewId)
    {
        auto found = mViews.find(viewId);
        if ((viewId == Engine::cGameView) || (found == mViews.end()))
        {
            return;
        }

        // the frames in progress may still show the target
        mDeviceResources->WaitForGpu();
        ReleaseRenderViewResources(found->second);
        mViews.erase(found);
    }

    /// set the size a render view is shown with, a view is drawn only in the frames that set it
    void EngineDX12::SetRenderViewSize(Id::Type viewId, Math::Int2 size)
    {
        // prevent zero sized textures when window is collapsed
        auto found = mViews.find(viewId);
        if ((found == mViews.end()) || (size.x <= 0) || (size.y <= 0))
        {
            return;
        }
        RenderView &renderView = found->second;
        if ((renderView.mWidth != size.x) || (renderView.mHeight != size.y))
        {
            renderView.mWidth = size.x;
            renderView.mHeight = size.y;
            renderView.mNeedsResize = true;
        }
        renderView.mShown = true;
    }

    /// get the size a render view is shown with, zero while it was never shown
    Math::Int2 EngineDX12::GetRenderViewSize(Id::Type viewId) const
    {
        auto found = mViews.find(viewId);
        return (found != mViews.end()) ? Math::Int2 { found->second.mWidth, found->second.mHeight } : Math::Int2 { 0, 0 };
    }

    /// get the handle the UI shows a render view with, its color, zero while the view has nothing to show
    qword EngineDX12::GetRenderViewHandle(Id::Type viewId)
    {
        auto found = mViews.find(viewId);
        if ((found == mViews.end()) || !found->second.mRenderTarget)
        {
            return 0;
        }
        return static_cast<qword>(mResourceDescriptors->GetGpuHandle(found->second.mSRVIndex).ptr);
    }
#endif

#pragma region Direct3D Resources
    void EngineDX12::CreateNewDeviceDependentResources()
    {
        auto device = mDeviceResources->GetD3DDevice();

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

        // the vertices and the indices of each mesh, a handle released since it was queued is not found and is skipped, a mesh whose geometry
        // can not be built keeps no buffers and is not drawn
        for (Id::Type meshId : mNewMeshes)
        {
            MeshData *meshData = mMeshes.Find(meshId);
            MeshPtr mesh = meshData ? meshData->mMesh.lock() : nullptr;
            if (!mesh)
            {
                continue;
            }
            const Mesh::Data &data = mesh->GetMeshData();
            if ((data.VertexCount() == 0) || data.mIndices.empty() || ((data.mIndices.size() % 3) != 0))
            {
                DebugLog::Error("Mesh {} has no geometry to build", mesh->Path().generic_string());
                continue;
            }

            // the vertices BasicEffect reads, from the channels of the mesh, a missing normal points up and missing texture coordinates are 0
            std::vector<VertexPositionNormalTexture> vertices(data.VertexCount());
            const bool hasNormals = data.Has(Mesh::Channel::Normal);
            const bool hasUVs = data.Has(Mesh::Channel::UV0);
            for (size_t vertex = 0; vertex < vertices.size(); vertex++)
            {
                const Math::Vector3 &position = data.mPositions[vertex];
                const Math::Vector3 normal = hasNormals ? data.mNormals[vertex] : Math::Vector3(0.f, 1.f, 0.f);
                const Math::Vector2 uv = hasUVs ? data.mUV0[vertex] : Math::Vector2();
                vertices[vertex].position = DirectX::XMFLOAT3(position.x, position.y, position.z);
                vertices[vertex].normal = DirectX::XMFLOAT3(normal.x, normal.y, normal.z);
                vertices[vertex].textureCoordinate = DirectX::XMFLOAT2(uv.x, uv.y);
            }
            if (FAILED(CreateStaticBuffer(device, resourceUpload, vertices, D3D12_RESOURCE_STATE_VERTEX_AND_CONSTANT_BUFFER,
                    meshData->mVertexBuffer.ReleaseAndGetAddressOf())) ||
                FAILED(CreateStaticBuffer(device, resourceUpload, data.mIndices, D3D12_RESOURCE_STATE_INDEX_BUFFER,
                    meshData->mIndexBuffer.ReleaseAndGetAddressOf())))
            {
                // a lost device is found when the frame is presented
                DebugLog::Error("Unable to build mesh {}", mesh->Path().generic_string());
                meshData->mVertexBuffer.Reset();
                meshData->mIndexBuffer.Reset();
                continue;
            }
            meshData->mVertexView = { meshData->mVertexBuffer->GetGPUVirtualAddress(), static_cast<UINT>(vertices.size() * sizeof(VertexPositionNormalTexture)),
                static_cast<UINT>(sizeof(VertexPositionNormalTexture)) };
            meshData->mIndexView = { meshData->mIndexBuffer->GetGPUVirtualAddress(), static_cast<UINT>(data.mIndices.size() * sizeof(uint32_t)),
                DXGI_FORMAT_R32_UINT };
            meshData->mSubMeshes.clear();
            for (size_t subMesh = 0; subMesh < mesh->SubMeshCount(); subMesh++)
            {
                const std::optional<Mesh::SubMesh> range = mesh->GetSubMesh(subMesh);
                meshData->mSubMeshes.emplace_back(range->mIndexStart, range->mIndexCount);
            }
        }

        auto uploadResourcesFinished = resourceUpload.End(
            mDeviceResources->GetCommandQueue());

        uploadResourcesFinished.wait();

        // NOTE: The pipeline state must match the render target format!
        // the targets of the render views match the BackBufferFormat
        RenderTargetState rtState(mDeviceResources->GetBackBufferFormat(),
            mDeviceResources->GetDepthBufferFormat());

        // only the front faces are drawn: a mesh has its front faces clockwise (Mesh::Data), the front of Direct3D, so the counterclockwise
        // ones are culled, a double sided material draws one sided until it has a pipeline of its own
        EffectPipelineStateDescription pd(
            &GeometricPrimitive::VertexType::InputLayout,
            CommonStates::Opaque,
            CommonStates::DepthDefault,
            CommonStates::CullCounterClockwise,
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
                bool nIsStandard = shaderPtr->Name() == Shader::cStandardName; //@REVIEW@ FIXME: detected shader
            }

            // lit per pixel by the lights of the scene only, every light off until a frame posts one, and the ambient light of the scene
            shaderData->mEffect = std::make_unique<BasicEffect>(device, EffectFlags::PerPixelLighting | EffectFlags::Texture, pd);
            BasicEffect *basicEffect = static_cast<BasicEffect *>(shaderData->mEffect.get());
            basicEffect->SetAmbientLightColor(XMVectorSet(cAmbientLight.x, cAmbientLight.y, cAmbientLight.z, 0.f));
            for (int light = 0; light < BasicEffect::MaxDirectionalLights; light++)
            {
                basicEffect->SetLightEnabled(light, false);
            }
        }

        mNewMeshes.clear();
        mNewTextures.clear();
        mNewShaders.clear();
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

        // the lines read the depth of the scene and do not write it, and their depth is clamped instead of clipped: a part of a line past the
        // far plane is drawn at the far plane, behind every object, and a part before the near plane at the near plane, in front of them
        D3D12_RASTERIZER_DESC lineRasterizer = CommonStates::CullNone;
        lineRasterizer.DepthClipEnable = FALSE;
        const RenderTargetState lineTarget(mDeviceResources->GetBackBufferFormat(), mDeviceResources->GetDepthBufferFormat());
        // a line is blended with what is drawn under it by the alpha of its color, opaque with an alpha of one
        const EffectPipelineStateDescription linePipeline(&VertexPositionColor::InputLayout, CommonStates::NonPremultiplied, CommonStates::DepthRead,
            lineRasterizer, lineTarget, D3D12_PRIMITIVE_TOPOLOGY_TYPE_LINE);
        mLineEffect = std::make_unique<BasicEffect>(device, EffectFlags::VertexColor, linePipeline);

        // the hidden parts pass the opposite of the test of the visible parts (less or equal), so a pixel of a line is drawn by one of the two
        D3D12_DEPTH_STENCIL_DESC hiddenLineDepth = CommonStates::DepthRead;
        hiddenLineDepth.DepthFunc = D3D12_COMPARISON_FUNC_GREATER;
        const EffectPipelineStateDescription hiddenLinePipeline(&VertexPositionColor::InputLayout, CommonStates::NonPremultiplied, hiddenLineDepth,
            lineRasterizer, lineTarget, D3D12_PRIMITIVE_TOPOLOGY_TYPE_LINE);
        mHiddenLineEffect = std::make_unique<BasicEffect>(device, EffectFlags::VertexColor, hiddenLinePipeline);
        mLineBatch = std::make_unique<PrimitiveBatch<VertexPositionColor>>(device);

        // the sprites are drawn like the lines, with the same blending, depth tests and depth clamp, the batches upload their index buffer
        ResourceUploadBatch spriteUpload(device);
        spriteUpload.Begin();
        const SpriteBatchPipelineStateDescription spritePipeline(lineTarget, &CommonStates::NonPremultiplied, &CommonStates::DepthRead, &lineRasterizer);
        mSpriteBatch = std::make_unique<SpriteBatch>(device, spriteUpload, spritePipeline);
        const SpriteBatchPipelineStateDescription hiddenSpritePipeline(lineTarget, &CommonStates::NonPremultiplied, &hiddenLineDepth, &lineRasterizer);
        mHiddenSpriteBatch = std::make_unique<SpriteBatch>(device, spriteUpload, hiddenSpritePipeline);

        // the texture of a primitive whose material has none, white, so the color of the material is drawn as it is
        static constexpr uint32_t cWhitePixel = 0xffffffff;
        const D3D12_SUBRESOURCE_DATA whiteData = { &cWhitePixel, sizeof(cWhitePixel), sizeof(cWhitePixel) };
        mWhiteTextureIndex = mResourceDescriptors->Allocate();
        if ((mWhiteTextureIndex == DynamicDescriptorHeap::InvalidIndex) ||
            FAILED(CreateTextureFromMemory(device, spriteUpload, 1, 1, DXGI_FORMAT_R8G8B8A8_UNORM, whiteData, mWhiteTexture.ReleaseAndGetAddressOf())))
        {
            throw std::runtime_error("Unable to create the white texture");
        }
        CreateShaderResourceView(device, mWhiteTexture.Get(), mResourceDescriptors->GetCpuHandle(mWhiteTextureIndex));
        spriteUpload.End(mDeviceResources->GetCommandQueue()).wait();

        CreateNewDeviceDependentResources();
    }

#ifdef EDITOR
    /// create the target of a render view, with its size and its clear color, false when the device has nothing left for it
    bool EngineDX12::CreateRenderViewResources(RenderView &renderView)
    {
        auto device = mDeviceResources->GetD3DDevice();

        // release previous resource
        renderView.mRenderTarget.Reset();
        renderView.mDepthStencil.Reset();

        // ensure the SRV descriptor of the color is allocated, a view that gets none is not drawn
        if (renderView.mSRVIndex == DynamicDescriptorHeap::InvalidIndex)
        {
            renderView.mSRVIndex = mResourceDescriptors->Allocate(true);
        }
        if (renderView.mSRVIndex == DynamicDescriptorHeap::InvalidIndex)
        {
            DebugLog::Error("No descriptor left for a render view");
            return false;
        }

        // ensure the descriptor heaps of the render target (RTV) and of the depth stencil target (DSV)
        if (!renderView.mRTVHeap)
        {
            D3D12_DESCRIPTOR_HEAP_DESC rtvHeapDesc = {};
            rtvHeapDesc.NumDescriptors = 1;
            rtvHeapDesc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV;
            rtvHeapDesc.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_NONE;
            ThrowIfFailed(device->CreateDescriptorHeap(&rtvHeapDesc, IID_PPV_ARGS(renderView.mRTVHeap.ReleaseAndGetAddressOf())));
        }
        if (!renderView.mDSVHeap)
        {
            D3D12_DESCRIPTOR_HEAP_DESC dsvHeapDesc = {};
            dsvHeapDesc.NumDescriptors = 1;
            dsvHeapDesc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_DSV;
            dsvHeapDesc.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_NONE;
            ThrowIfFailed(device->CreateDescriptorHeap(&dsvHeapDesc, IID_PPV_ARGS(renderView.mDSVHeap.ReleaseAndGetAddressOf())));
        }

        // define render target desc
        D3D12_RESOURCE_DESC rtDesc = {};
        rtDesc.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
        rtDesc.Alignment = 0;
        rtDesc.Width = renderView.mWidth;
        rtDesc.Height = renderView.mHeight;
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
        dsDesc.Width = renderView.mWidth;
        dsDesc.Height = renderView.mHeight;
        dsDesc.DepthOrArraySize = 1;
        dsDesc.MipLevels = 1;
        dsDesc.Format = DXGI_FORMAT_D32_FLOAT;
        dsDesc.SampleDesc.Count = 1;
        dsDesc.SampleDesc.Quality = 0;
        dsDesc.Layout = D3D12_TEXTURE_LAYOUT_UNKNOWN;
        dsDesc.Flags = D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL;

        // define optimized clear value, the background color the frames are cleared with
        D3D12_CLEAR_VALUE rtClearValue = {};
        rtClearValue.Format = mDeviceResources->GetBackBufferFormat();
        memcpy(rtClearValue.Color, &renderView.mClearColor, sizeof(float) * 4);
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

        // start in SRV state so it is ready for ImGui in first frame (or transitioned before draw)
        ThrowIfFailed(device->CreateCommittedResource(
            &heapProps,
            D3D12_HEAP_FLAG_NONE,
            &rtDesc,
            D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE,
            &rtClearValue,
            IID_PPV_ARGS(renderView.mRenderTarget.ReleaseAndGetAddressOf())
        ));
        renderView.mRenderTarget->SetName(L"SceneRenderTarget");
        renderView.mState = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
        ThrowIfFailed(device->CreateCommittedResource(
            &heapProps,
            D3D12_HEAP_FLAG_NONE,
            &dsDesc,
            D3D12_RESOURCE_STATE_DEPTH_WRITE,
            &dsClearValue,
            IID_PPV_ARGS(renderView.mDepthStencil.ReleaseAndGetAddressOf())
        ));
        renderView.mDepthStencil->SetName(L"SceneDepthStencil");

        // create RTV in the heap of the view
        device->CreateRenderTargetView(renderView.mRenderTarget.Get(), nullptr, renderView.mRTVHeap->GetCPUDescriptorHandleForHeapStart());

        // create SRV in the main descriptor heap (for ImGui/Shaders)
        // the view gives an alpha of one whatever was rendered: a panel shows the scene as it is and blends nothing,
        // like the back buffer of a game build, that ignores the alpha
        D3D12_SHADER_RESOURCE_VIEW_DESC sceneSrvDesc = {};
        sceneSrvDesc.Shader4ComponentMapping = D3D12_ENCODE_SHADER_4_COMPONENT_MAPPING(
            D3D12_SHADER_COMPONENT_MAPPING_FROM_MEMORY_COMPONENT_0, D3D12_SHADER_COMPONENT_MAPPING_FROM_MEMORY_COMPONENT_1,
            D3D12_SHADER_COMPONENT_MAPPING_FROM_MEMORY_COMPONENT_2, D3D12_SHADER_COMPONENT_MAPPING_FORCE_VALUE_1);
        sceneSrvDesc.Format = rtDesc.Format;
        sceneSrvDesc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
        sceneSrvDesc.Texture2D.MipLevels = 1;
        device->CreateShaderResourceView(renderView.mRenderTarget.Get(), &sceneSrvDesc, mResourceDescriptors->GetCpuHandle(renderView.mSRVIndex));

        // create DSV in the heap of the view
        D3D12_DEPTH_STENCIL_VIEW_DESC dsvDesc = {};
        dsvDesc.Format = DXGI_FORMAT_D32_FLOAT;
        dsvDesc.ViewDimension = D3D12_DSV_DIMENSION_TEXTURE2D;
        device->CreateDepthStencilView(renderView.mDepthStencil.Get(), &dsvDesc, renderView.mDSVHeap->GetCPUDescriptorHandleForHeapStart());
        return true;
    }

    /// release the target of a render view, the GPU must be done with it
    void EngineDX12::ReleaseRenderViewResources(RenderView &renderView)
    {
        if (mResourceDescriptors)
        {
            mResourceDescriptors->Free(renderView.mSRVIndex);
        }
        renderView.mSRVIndex = DynamicDescriptorHeap::InvalidIndex;
        renderView.mRenderTarget.Reset();
        renderView.mDepthStencil.Reset();
        renderView.mRTVHeap.Reset();
        renderView.mDSVHeap.Reset();
    }
#endif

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

        // the targets of the render views are created again, on the restored device, before they are drawn
        for (auto &[viewId, renderView] : mViews)
        {
            ReleaseRenderViewResources(renderView);
            renderView.mNeedsResize = true;
        }
#endif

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
            meshData.mVertexBuffer.Reset();
            meshData.mIndexBuffer.Reset();
            meshData.mSubMeshes.clear();
            mNewMeshes.push_back(meshId);
        });
        mHiddenSpriteBatch.reset();
        mSpriteBatch.reset();
        mLineBatch.reset();
        mHiddenLineEffect.reset();
        mLineEffect.reset();
        mWhiteTexture.Reset();
        mWhiteTextureIndex = DynamicDescriptorHeap::InvalidIndex;
        mResourceDescriptors.reset();
        mStates.reset();
        mGraphicsMemory.reset();
    }

    void EngineDX12::OnDeviceRestored()
    {
        CreateDeviceDependentResources();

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
