//==============================================================================================================================================================================
/// \file
/// \brief     Application interface
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================
#pragma once

#include "lDefs.h"
#include "lMath.h"
#include "lAssetManager.h"

/// Lumen namespace
namespace Lumen
{
    CLASS_PTR_DEF(Engine);
    CLASS_WEAK_PTR_DEF(Engine);
    CLASS_WEAK_PTR_DEF(Application);
#ifdef EDITOR
    CLASS_PTR_DEF(Editor);
#endif

    /// Application class
    class Application
    {
        CLASS_NO_COPY_MOVE(Application);
        friend class Engine;

    public:
        /// application state
        enum class State { Running, Paused, Stepping, Stepped, Stopping, Stopped, Quit, None };

        /// get engine
        [[nodiscard]] EngineWeakPtr GetEngine();

        /// set engine
        void SetEngine(const EngineWeakPtr &engine);

        /// initialize application
        virtual void Initialize(const ApplicationWeakPtr &application);

        /// shutdown application
        virtual void Shutdown();

        /// get winwdow size
        virtual void GetWindowSize(int &width, int &height) = 0;

        /// TEMP DELME!
        virtual void New() = 0;

        /// TEMP DELME!
        virtual void Open() = 0;

        /// get delta time, the interval from the last frame to the current one, the fixed step while a fixed step runs
        [[nodiscard]] float DeltaTime() const;

        /// get the interval of the fixed step, in seconds, at which FixedUpdate and physics run
        [[nodiscard]] float FixedDeltaTime() const;

        /// get time
        [[nodiscard]] float Time() const;

        /// get application's background color
        [[nodiscard]] const Math::Vector4 &BackgroundColor() const;

        /// quit application
        void Quit();

#ifdef EDITOR
        /// get application state
        [[nodiscard]] State GetState();

        /// start application
        void Start();

        /// stop application
        void Stop();

        /// pause application
        void Pause();

        /// step application
        void Step();
#endif

    protected:
        /// constructs application
        explicit Application();

        /// virtual destructor
        virtual ~Application();

#ifdef EDITOR
        /// process asset changes
        void ProcessAssetChanges(std::vector<AssetManager::AssetChange> &&assetBatch);

        /// run editor
        void Editor();
#endif

        /// run application
        bool Run(float deltaTime);

    private:
        /// private implementation
        CLASS_PIMPL_DEF(Impl);
    };
}
