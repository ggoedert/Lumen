//==============================================================================================================================================================================
/// \file
/// \brief     Engine platform virtual interface
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================
#pragma once

#include "lEngine.h"

/// Lumen namespace
namespace Lumen
{
    /// EnginePlatform class
    class EnginePlatform
    {
        CLASS_NO_COPY_MOVE(EnginePlatform);
        CLASS_PTR_MAKER(EnginePlatform);

    public:
        /// constructs an engine
        explicit EnginePlatform() = default;

        /// virtual destroys engine
        virtual ~EnginePlatform() = default;

        /// set owner
        void SetOwner(EngineWeakPtr owner) { mOwner = owner; }

        /// get owner
        EngineWeakPtr GetOwner() { return mOwner; }

        /// set configuration
        virtual bool Config(const Object &config) = 0;

        /// initialization and management
        virtual bool Initialize() = 0;

#ifdef EDITOR
        /// check if initialized
        virtual bool Initialized() = 0;
#endif

        /// shutdown
        virtual void Shutdown() = 0;

        /// basic game loop
        virtual bool Run(std::function<bool()> update, std::function<void()> preRender) = 0;

        /// get elapsed time since last run
        virtual float GetElapsedTime() = 0;

#ifdef EDITOR
        /// get executable name
        virtual std::string GetExecutableName() const = 0;

        /// get settings
        virtual Engine::Settings GetSettings() = 0;

        /// set settings
        virtual void SetSettings(Engine::Settings &settings) = 0;

        /// check if light theme is used
        virtual bool IsLightTheme() const = 0;
#endif

        /// get fullscreen size
        virtual void GetFullscreenSize(int &width, int &height) const = 0;

        /// post event
        virtual void PostEvent(EventUniquePtr event) = 0;

        /// post render command
        virtual void PostRenderCommand(RenderCommandUniquePtr renderCommand) = 0;

        /// create a texture
        virtual Id::Type CreateTexture(const TexturePtr &texture, int width, int height) = 0;

        /// release a texture
        virtual void ReleaseTexture(Id::Type texId) = 0;

        /// whether the platform can ask for the data of a texture again (to rebuild it after a lost device), textures then keep their data
        virtual bool ReloadsTextureData() const = 0;

        /// create a shader
        virtual Id::Type CreateShader(const ShaderPtr &shader) = 0;

        /// release a shader
        virtual void ReleaseShader(Id::Type shaderId) = 0;

        /// create a mesh
        virtual Id::Type CreateMesh(const MeshPtr &mesh) = 0;

        /// release a mesh
        virtual void ReleaseMesh(Id::Type meshId) = 0;

#ifdef EDITOR
        /// create a render view
        virtual Id::Type CreateRenderView() = 0;

        /// release a render view
        virtual void ReleaseRenderView(Id::Type viewId) = 0;

        /// set the size a render view is shown with, a view is drawn only in the frames that set it
        virtual void SetRenderViewSize(Id::Type viewId, Math::Int2 size) = 0;

        /// get the size a render view is shown with, zero while it was never shown
        virtual Math::Int2 GetRenderViewSize(Id::Type viewId) const = 0;

        /// get the handle the UI shows a render view with, its color or its depth, zero while the view has nothing to show
        virtual qword GetRenderViewHandle(Id::Type viewId, bool depth) = 0;
#endif

    private:
        /// owner
        EngineWeakPtr mOwner;
    };
}
