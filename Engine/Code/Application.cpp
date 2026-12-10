//==============================================================================================================================================================================
/// \file
/// \brief     application
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================

#include "lApplication.h"
#include "lCamera.h"
#include "lSceneManager.h"
#include "lFolderFileSystem.h"
#include "lInput.h"

/// \cond
#include <algorithm>
/// \endcond

#ifdef EDITOR
#include "lEditor.h"
#endif

using namespace Lumen;

/// Application::Impl class
class Application::Impl
{
    CLASS_NO_COPY_MOVE(Impl);
    CLASS_PTR_UNIQUEMAKER(Impl);
    friend class Application;

public:
    /// constructs application
    explicit Impl() = default;

    /// destructor
    ~Impl() = default;

    /// get engine
    [[nodiscard]] EngineWeakPtr GetEngine() { return mEngine; }

    /// set engine
    void SetEngine(const EngineWeakPtr &engine);

    /// initialize application
    void Initialize(const ApplicationWeakPtr &application);

    /// shutdown application
    void Shutdown();

    /// get delta time
    [[nodiscard]] float DeltaTime() const { return mDeltaTime; }

    /// get time
    [[nodiscard]] float Time() const { return mTime; }

    /// interval of the fixed step, in seconds
    static constexpr float cFixedDeltaTime = 1.f / 60.f;

    /// most fixed steps in a frame, a slower frame runs the game slower rather than falling further behind
    static constexpr int cMaxFixedSteps = 5;

    /// get background color
    [[nodiscard]] const Math::Vector4 &BackgroundColor() const;

protected:
#ifdef EDITOR
    /// process asset changes
    void ProcessAssetChanges(std::vector<AssetManager::AssetChange> &&assetBatch);

    /// run editor
    void Editor();
#endif

    /// run the fixed steps that the time of a frame holds, with the time left from the frames before
    void RunFixed(float deltaTime);

    /// run application
    bool Run(float deltaTime);

#ifdef EDITOR
    /// get application state
    [[nodiscard]] State GetState();

    /// start application
    void Start();

    /// pause application
    void Pause();

    /// step application
    void Step();

    /// stop application
    void Stop();
#endif

    /// quit application
    void Quit();

private:
    /// default background color
    static constexpr Math::Vector4 DefaultBackgroundColor { 1.f, 0.8f, 0.f, 1.f };

    /// engine pointer
    EngineWeakPtr mEngine;

    /// assets file system
    IFileSystemPtr mAssetsFileSystem;

    /// library file system
    IFileSystemPtr mLibraryFileSystem;

#ifndef EDITOR
    /// application previous state
    State mPreviousState { State::Running };

    /// application state
    State mState { State::Running };
#else
    /// application previous state
    State mPreviousState { State::Stopped };

    /// application state
    State mState { State::Stopped };

    /// editor pointer
    EditorPtr mEditor;
#endif

    /// interval in seconds from the last frame to the current one
    float mDeltaTime { 0.f };

    /// time at the beginning of the current frame
    float mTime { 0.f };

    /// time not yet run at the fixed step, less than one step after a frame
    float mFixedTime { 0.f };
};

/// set engine
void Application::Impl::SetEngine(const EngineWeakPtr &engine)
{
    mEngine = engine;
}

/// initialize application
void Application::Impl::Initialize(const ApplicationWeakPtr &application)
{
#ifdef EDITOR
    mAssetsFileSystem = FolderFileSystem::MakePtr("Assets");
    mAssetsFileSystem->Initialize(false);
#else
    //@@REVIEW@@ in game mode this should be some pack file system, but for now we will use the folder file system
    mAssetsFileSystem = FolderFileSystem::MakePtr("Assets");
    mAssetsFileSystem->Initialize(false);
#endif
    FileSystem::RegisterFileSystem("Assets", mAssetsFileSystem);

    mLibraryFileSystem = FolderFileSystem::MakePtr("Library");
    mLibraryFileSystem->Initialize(true);
    FileSystem::RegisterFileSystem("Library", mLibraryFileSystem);

#ifdef EDITOR
    mEditor = Editor::MakePtr(application);
    mEditor->Initialize();
#endif
}

/// shutdown application
void Application::Impl::Shutdown()
{
#ifdef EDITOR
    mEditor->Shutdown();
#endif
}

#ifdef EDITOR
/// process asset changes
void Application::Impl::ProcessAssetChanges(std::vector<AssetManager::AssetChange> &&assetBatch)
{
    mEditor->ProcessAssetChanges(std::move(assetBatch));
}

/// run editor
void Application::Impl::Editor()
{
    static bool firstrun = true;
    if (firstrun)
    {
        firstrun = false;
        mEditor->FirstRun();
    }
    mEditor->Run();
}
#endif

/// run application
bool Application::Impl::Run(float deltaTime)
{
#ifdef EDITOR
    if (mPreviousState == State::Stopped && mState == State::Running)
    {
        SceneManager::CaptureSnapshot();
    }
    else if (mPreviousState == State::Stopping && mState == State::Stopped)
    {
        SceneManager::RestoreSnapshot();
    }
#endif

    if (mPreviousState != mState)
    {
        mPreviousState = mState;
        SceneManager::OnState(mState);
    }

#ifndef EDITOR
    if (mState == State::Running)
    {
        mDeltaTime = deltaTime;
        mTime += mDeltaTime;
        RunFixed(mDeltaTime);
        SceneManager::Interpolate(mFixedTime / cFixedDeltaTime);
        SceneManager::Run();
        return true;
    }
    return false;
#else
    switch (mState)
    {
    case State::Running:
        mDeltaTime = deltaTime;
        mTime += mDeltaTime;
        RunFixed(mDeltaTime);
        SceneManager::Interpolate(mFixedTime / cFixedDeltaTime);
        SceneManager::Run();
        break;
    case State::Paused:
        mDeltaTime = 0.f;
        SceneManager::Run();
        mState = State::Stepped;
        break;
    case State::Stepping:
        mDeltaTime = 1.f / 30.f;
        mTime += mDeltaTime;
        RunFixed(mDeltaTime);
        SceneManager::Interpolate(1.f); // a step shows where the bodies are
        SceneManager::Run();
        mState = State::Stepped;
        break;
    case State::Stepped:
        mDeltaTime = 0.f;
        SceneManager::Run();
        break;
    case State::Stopping:
        mDeltaTime = 0.f;
        Input::Reset(); // the cursor lock and the vibration end with the game
        mTime = 0.f;
        mFixedTime = 0.f;
        //SceneManager::Run();
        mState = State::Stopped;
        break;
    case State::Stopped:
        mDeltaTime = 0.f;
        SceneManager::Run();
        break;
    case State::Quit:
        return false;
        break;
    }
    return true;
#endif
}

/// run the fixed steps that the time of a frame holds
void Application::Impl::RunFixed(float deltaTime)
{
    // while a fixed step runs, the delta time is the step, Time.deltaTime is in FixedUpdate
    mFixedTime += deltaTime;
    int steps = 0;
    while ((mFixedTime >= cFixedDeltaTime) && (steps < cMaxFixedSteps))
    {
        mFixedTime -= cFixedDeltaTime;
        steps++;
        mDeltaTime = cFixedDeltaTime;
        SceneManager::FixedRun();
    }
    mDeltaTime = deltaTime;

    // the time that the steps could not catch up with is dropped
    if (steps == cMaxFixedSteps)
    {
        mFixedTime = std::min(mFixedTime, cFixedDeltaTime);
    }
}

#ifdef EDITOR
/// get application state
Application::State Application::Impl::GetState()
{
    return mState;
}

/// start application
void Application::Impl::Start()
{
    // there is nothing to play without a scene
    if (!SceneManager::CurrentScene())
    {
        DebugLog::Warning("Unable to start, no scene is loaded");
        return;
    }
    mState = State::Running;
}

/// stop application
void Application::Impl::Stop()
{
    mState = State::Stopping;
}

/// pause application
void Application::Impl::Pause()
{
    // pause toggles a game that is playing, it does not start one that is stopped
    if (mState == State::Running)
    {
        mState = State::Paused;
    }
    else if ((mState == State::Paused) || (mState == State::Stepping) || (mState == State::Stepped))
    {
        mState = State::Running;
    }
}

/// step application
void Application::Impl::Step()
{
    // step advances a game that is playing or paused, a stopped one has no snapshot to go back to
    if ((mState == State::Running) || (mState == State::Paused) || (mState == State::Stepped))
    {
        mState = State::Stepping;
    }
}
#endif

/// quit application
void Application::Impl::Quit()
{
    mState = State::Quit;
}

/// get background color
const Math::Vector4 &Application::Impl::BackgroundColor() const
{
    Components cameras = SceneManager::GetComponents(Camera::Type());
    if (!cameras.empty())
    {
        if (ComponentPtr cameraPtr = cameras.front().lock())
        {
            return std::static_pointer_cast<Camera>(cameraPtr)->GetBackgroundColor();
        }
    }
    return DefaultBackgroundColor;
}

//==============================================================================================================================================================================

/// constructs application
Application::Application() : mImpl(Application::Impl::MakeUniquePtr()) {}

/// virtual destructor
Application::~Application() = default;

/// get engine
[[nodiscard]] EngineWeakPtr Application::GetEngine()
{
    return mImpl->GetEngine();
}

/// set engine
void Application::SetEngine(const EngineWeakPtr &engine)
{
    mImpl->SetEngine(engine);
}

/// initialize application
void Application::Initialize(const ApplicationWeakPtr &application)
{
    mImpl->Initialize(application);
}

/// shutdown application
void Application::Shutdown()
{
    mImpl->Shutdown();
}

/// get delta time
float Application::DeltaTime() const
{
    return mImpl->DeltaTime();
}

/// get time
float Application::Time() const
{
    return mImpl->Time();
}

/// get the interval of the fixed step
float Application::FixedDeltaTime() const
{
    return Impl::cFixedDeltaTime;
}

/// get background color
const Math::Vector4 &Application::BackgroundColor() const
{
    return mImpl->BackgroundColor();
}

/// quit application
void Application::Quit()
{
    return mImpl->Quit();
}

#ifdef EDITOR
/// get application state
Application::State Application::GetState()
{
    return mImpl->GetState();
}

/// start application
void Application::Start()
{
    mImpl->Start();
}

/// stop application
void Application::Stop()
{
    mImpl->Stop();
}

/// pause application
void Application::Pause()
{
    mImpl->Pause();
}

/// step application
void Application::Step()
{
    mImpl->Step();
}

/// process asset changes
void Application::ProcessAssetChanges(std::vector<AssetManager::AssetChange> &&assetBatch)
{
    return mImpl->ProcessAssetChanges(std::move(assetBatch));
}

/// run editor
void Application::Editor()
{
    return mImpl->Editor();
}
#endif

/// run application
bool Application::Run(float deltaTime)
{
    return mImpl->Run(deltaTime);
}
