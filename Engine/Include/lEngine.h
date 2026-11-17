//==============================================================================================================================================================================
/// \file
/// \brief     Engine interface
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================
#pragma once

#include "lDefs.h"
#include "lId.h"
#include "lEvent.h"
#include "lRenderCommand.h"
#include "lFileSystem.h"
#include "lApplication.h"
#include "lMath.h"

/// Lumen namespace
namespace Lumen
{
    CLASS_PTR_DEF(Engine);
    CLASS_WEAK_PTR_DEF(Engine);
    CLASS_PTR_DEF(EnginePlatform);
    CLASS_PTR_DEF(Application);
    CLASS_WEAK_PTR_DEF(Application);
    CLASS_PTR_DEF(Texture);
    CLASS_PTR_DEF(Shader);
    CLASS_PTR_DEF(Mesh);

    /// Engine class
    class Engine : public std::enable_shared_from_this<Engine>
    {
        CLASS_NO_DEFAULT_CTOR(Engine);
        CLASS_NO_COPY_MOVE(Engine);

    public:
        /// render view of the game, the one the camera of a scene is posted for: the screen in a game build, the Game panel in the editor
        static constexpr Id::Type cGameView = 0;

#ifdef EDITOR
        struct Settings
        {
            int mPosX = 0;
            int mPosY = 0;
            int mWidth = 0;
            int mHeight = 0;
            bool mIsMaximized = true;
            std::vector<std::string> mImGuiIni;
        };
#endif

        /// create a smart pointer version of the engine
        static EnginePtr MakePtr(EnginePlatform *platform, const ApplicationPtr &application);

        /// destructor
        ~Engine();

        /// get application
        [[nodiscard]] ApplicationWeakPtr GetApplication() const;
        
        /// debug log, implemented at platform level
        static void DebugOutput(const std::string &message);

        /// initialization and management
        bool Initialize(const Object &config);

#ifdef EDITOR
        /// check if initialized
        bool Initialized();
#endif

        /// shutdown
        void Shutdown();

        /// new project
        bool New();

        /// open project
        bool Open();

        /// basic game loop
        bool Run();

#ifdef EDITOR
        /// get executable name
        [[nodiscard]] std::string GetExecutableName() const;

        /// get windows settings
        [[nodiscard]] Settings GetSettings() const;

        /// set windows settings
        void SetSettings(Settings &settings);

        /// check if light theme is used
        [[nodiscard]] bool IsLightTheme() const;

        /// process asset changes
        void ProcessAssetChanges(std::vector<AssetManager::AssetChange> &&assetBatch);
#endif

        /// get fullscreen size
        void GetFullscreenSize(int &width, int &height) const;

        /// post event
        void PostEvent(EventUniquePtr event);

        /// post render command
        void PostRenderCommand(RenderCommandUniquePtr renderCommand);

        /// create a texture
        [[nodiscard]] Id::Type CreateTexture(const TexturePtr &texture, int width, int height);

        /// release a texture
        void ReleaseTexture(Id::Type texId);

        /// whether the platform can ask for the data of a texture again, textures then keep their data
        [[nodiscard]] bool ReloadsTextureData() const;

        /// create a shader
        [[nodiscard]] Id::Type CreateShader(const ShaderPtr &shader);

        /// release a shader
        void ReleaseShader(Id::Type shaderId);

        /// create a mesh
        [[nodiscard]] Id::Type CreateMesh(const MeshPtr &mesh);

        /// release a mesh
        void ReleaseMesh(Id::Type meshId);

#ifdef EDITOR
        /// create a render view, a target the scene is drawn into from the camera posted for it, for a panel of the editor to show
        [[nodiscard]] Id::Type CreateRenderView();

        /// release a render view, the view of the game is never released
        void ReleaseRenderView(Id::Type viewId);

        /// set the size a render view is shown with, in every frame that shows it: a view is drawn only in those frames
        void SetRenderViewSize(Id::Type viewId, Math::Int2 size);

        /// get the size a render view is shown with, zero while it was never shown
        [[nodiscard]] Math::Int2 GetRenderViewSize(Id::Type viewId) const;

        /// get the handle the UI shows a render view with, its color or its depth, zero while the view has nothing to show
        [[nodiscard]] qword GetRenderViewHandle(Id::Type viewId, bool depth);
#endif

    private:
        /// constructor
        explicit Engine(EnginePlatform *platform, const ApplicationPtr &application);

        /// private implementation
        CLASS_PIMPL_DEF(Impl);
    };
}
