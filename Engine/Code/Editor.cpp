//==============================================================================================================================================================================
/// \file
/// \brief     Editor
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================
#ifdef EDITOR

#include "lEditor.h"
#include "lEditorPreferences.h"
#include "lEditorGridSnap.h"
#include "lEditorTools.h"
#include "lEditorScene.h"
#include "lEditorGame.h"
#include "lEditorSelection.h"
#include "lEditorHierarchy.h"
#include "lEditorInspector.h"
#include "lEditorContent.h"
#include "lEditorLog.h"
#include "lEditorCreate.h"
#include "lEntity.h"
#include "lImGuiLib.h"
#include "lEngine.h"
#include "lInput.h"
#include "lAsset.h"
#include "lSceneManager.h"

/// \cond
#include <algorithm>
#include <fstream>
/// \endcond

using namespace Lumen;

/// Editor::Impl class
class Editor::Impl
{
    CLASS_NO_DEFAULT_CTOR(Impl);
    CLASS_NO_COPY_MOVE(Impl);
    CLASS_PTR_UNIQUEMAKER(Impl);
    friend class Editor;

public:
    /// settings version
    inline static constexpr dword SettingsVersion = 0x0004;

    /// number of scene panels, each one looks at the scene from a camera of its own
    inline static constexpr size_t ScenePanelCount = 4;

    /// editor settings
    struct Settings
    {
        /// settings version
        dword version = 0;

        /// hierarchy window visibility
        bool hierarchy = true;

        /// inspector window visibility
        bool inspector = true;

        /// scene windows visibility, the first one is shown
        bool scene[ScenePanelCount] = { true };

        /// game window visibility
        bool game = true;

        /// content window visibility
        bool content = true;

        /// log window visibility
        bool log = true;

        /// theme index
        int theme = 0;

        /// whether the game is shown maximized while it plays
        bool maximizeOnPlay = false;
    };

    /// arrangements of the panels the Window menu sets
    enum class Layout
    {
        Default,  ///< the Hierarchy, the Scene and the Game in tabs, the Inspector, side by side over the Content and the Log
        TwoWide,  ///< four columns: the Hierarchy, the Scene over the Game, the Content and the Log in tabs, the Inspector
        FourSplit ///< the default with the Scene, Scene 2, Scene 3 and the Game in a 2 by 2 grid in the middle, the scene panels orthographic from above, the front and the side
    };

    /// constructs editor
    explicit Impl(const ApplicationWeakPtr &application);

    /// destructor
    ~Impl();

    /// initialize editor
    void Initialize();

    /// shutdown editor
    void Shutdown();

    /// log callback
    void LogCallback(DebugLog::LogLevel level, std::string_view message);

    /// editor first run
    void FirstRun();

    /// process asset changes
    void ProcessAssetChanges(std::vector<AssetManager::AssetChange> &&assetBatch);

    /// run editor
    void Run();

    /// arrange the panels in a layout and show the ones it uses
    void ApplyLayout(Layout layout);
private:

    /// run top bar
    void RunTopBar();

    /// Q, W, E and R pick the Hand, Move, Rotate and Scale tools
    void RunToolShortcuts();

    /// Ctrl+D copies the selected entity and Delete destroys it
    void RunEntityShortcuts();

    /// let the game have input while it plays and the Game panel is focused, Shift+F1 gives the keys back to the editor
    void RunGameInput();

    /// run every panel, docked in the dockspace or floating
    void RunPanels(const Lumen::EnginePtr &engine);

    /// run only the game, maximized over the work area, no other panel is drawn and no Scene panel draws its view
    void RunMaximizedGame(const Lumen::EnginePtr &engine);

    /// whether the game plays: running, paused or stepped
    [[nodiscard]] bool IsPlaying() const;

    /// create an entity of a kind from the Entity menu, a root at the origin, and select it
    void CreateEntity(EditorCreate::Kind kind);

    /// copy the selected entity and select the copy
    void DuplicateSelected();

    /// destroy the selected entity, with its children
    void DeleteSelected();

    /// run status Bar
    void RunStatusBar();

    /// whether the current scene can be saved
    [[nodiscard]] bool CanSave() const;

    /// save the project: what was changed in the asset the Inspector edits, and the current scene when it can be saved
    void Save();

    /// current viewport
    ImGuiViewport *mViewport;

    /// main dockspace id, the central node after a layout splits it
    ImGuiID mDockMainId;

    /// id of the dockspace over the main viewport, kept alive without being drawn while the game is maximized
    ImGuiID mDockSpaceId = 0;

    /// key of the views of the Scene panels in the editor settings, an array in the order of the panels
    inline static const char *sSceneViewsKey = "SceneViews";

    /// cached settings
    Settings mSettings;

    /// application pointer
    ApplicationWeakPtr mApplication;

    /// whether the windows have to be docked in their default places
    bool mNeedLayoutSetup;

    /// selection, shared with the panels
    EditorSelectionPtr mSelection;

    /// tools of the Scene panels, shared with the toolbar and the Grid and Snapping dialog
    EditorToolsPtr mEditorTools;

    /// app preferences
    EditorPreferencesPtr mEditorPreferences;

    /// grid and snapping dialog
    EditorGridSnapPtr mEditorGridSnap;

    /// app hierarchy
    EditorHierarchyPtr mEditorHierarchy;

    /// app inspector
    EditorInspectorPtr mEditorInspector;

    /// app scenes
    std::vector<EditorScenePtr> mEditorScenes;

    /// app game
    EditorGamePtr mEditorGame;

    /// app content
    EditorContentPtr mEditorContent;

    /// app log
    EditorLogPtr mEditorLog;
};

/// constructs editor
Editor::Impl::Impl(const ApplicationWeakPtr &application) :
    mViewport(nullptr), mDockMainId(0), mApplication(application), mNeedLayoutSetup(true), mSelection(EditorSelection::MakePtr()), mEditorTools(EditorTools::MakePtr()),
    mEditorPreferences(EditorPreferences::MakePtr()), mEditorGridSnap(EditorGridSnap::MakePtr(mEditorTools)), mEditorHierarchy(EditorHierarchy::MakePtr(mSelection)),
    mEditorInspector(EditorInspector::MakePtr(mSelection)), mEditorGame(EditorGame::MakePtr())
{
    for (size_t i = 0; i < ScenePanelCount; i++)
    {
        mEditorScenes.push_back(EditorScene::MakePtr(mSelection, mEditorTools, static_cast<int>(i)));
    }
    Lumen::EnginePtr engine;
    if (Lumen::ApplicationPtr applicationLock = mApplication.lock())
    {
        engine = applicationLock->GetEngine().lock();
    }
    if (!engine)
    {
        throw std::runtime_error("Editor::Impl::Impl no valid application or engine");
    }
    mEditorContent = EditorContent::MakePtr(mSelection);
    mEditorLog = EditorLog::MakePtr(engine->GetExecutableName() + ".log");
}

/// destructor, the log callback captures this editor and must not outlive it, what is logged from here on is kept for the next callback
Editor::Impl::~Impl()
{
    Lumen::DebugLog::SetCallback(nullptr);
}

/// initialize editor
void Editor::Impl::Initialize()
{
    // use lambda to forward log messages to our callback
    Lumen::DebugLog::SetCallback([this](DebugLog::LogLevel level, std::string_view msg) { this->LogCallback(level, msg); });

    // setup settings path
    std::filesystem::path inFile = "Settings/User.settings";
    Lumen::DebugLog::Info("Editor::Impl::Initialize loading {}", inFile.generic_string());

    if (!std::filesystem::exists(inFile))
    {
        Lumen::DebugLog::Warning("Editor::Impl::Initialize user settings file does not exist, {}", inFile.generic_string());
        return;
    }

    try
    {
        if (auto application = mApplication.lock())
        {
            if (auto engine = application->GetEngine().lock())
            {
                // set engine settings
                Engine::Settings engineSettings = engine->GetSettings();
                std::ifstream file(inFile);
                Serialized::Type in;
                file >> in;
                if (in.contains("Engine") && in["Engine"].is_object())
                {
                    Serialized::Type inEngineSettings = in["Engine"];
                    engineSettings.mPosX = inEngineSettings.value("PosX", engineSettings.mPosX);
                    engineSettings.mPosY = inEngineSettings.value("PosY", engineSettings.mPosY);
                    engineSettings.mWidth = inEngineSettings.value("Width", engineSettings.mWidth);
                    engineSettings.mHeight = inEngineSettings.value("Height", engineSettings.mHeight);
                    engineSettings.mIsMaximized = inEngineSettings.value("Maximized", engineSettings.mIsMaximized);
                    engineSettings.mImGuiIni = inEngineSettings.value("ImGuiIni", engineSettings.mImGuiIni);
                }
                engine->SetSettings(engineSettings);

                // set editor settings
                if (in.contains("Editor") && in["Editor"].is_object())
                {
                    Serialized::Type inEditorSettings = in["Editor"];
                    mSettings.version = inEditorSettings.value("Version", mSettings.version);
                    mSettings.hierarchy = inEditorSettings.value(EditorHierarchy::Name(), mSettings.hierarchy);
                    mSettings.inspector = inEditorSettings.value(EditorInspector::Name(), mSettings.inspector);
                    for (size_t i = 0; i < ScenePanelCount; i++)
                    {
                        mSettings.scene[i] = inEditorSettings.value(mEditorScenes[i]->Name(), mSettings.scene[i]);
                    }
                    mSettings.game = inEditorSettings.value(EditorGame::Name(), mSettings.game);
                    mSettings.content = inEditorSettings.value(EditorContent::Name(), mSettings.content);
                    mSettings.log = inEditorSettings.value(EditorLog::Name(), mSettings.log);
                    mSettings.theme = inEditorSettings.value("Theme", mSettings.theme);
                    mSettings.maximizeOnPlay = inEditorSettings.value("MaximizeOnPlay", mSettings.maximizeOnPlay);
                    mEditorTools->Load(inEditorSettings);

                    // the view of each Scene panel, in the order of the panels, one missing keeps its default
                    if (inEditorSettings.contains(sSceneViewsKey) && inEditorSettings[sSceneViewsKey].is_array())
                    {
                        const Serialized::Type &views = inEditorSettings[sSceneViewsKey];
                        for (size_t i = 0; (i < ScenePanelCount) && (i < views.size()); i++)
                        {
                            mEditorScenes[i]->Load(views[i]);
                        }
                    }
                }

                // versioning conversion, a layout saved by another version has no place for the windows added since, it is set up again
                mNeedLayoutSetup = (mSettings.version != SettingsVersion);
                if (mNeedLayoutSetup)
                {
                    Lumen::DebugLog::Warning("Editor::Impl::Initialize Settings needs conversion: 0x{:08X} to 0x{:08X}, the window layout is reset", mSettings.version, SettingsVersion);
                    mSettings.version = SettingsVersion;
                }
            }
        }
    }
    catch (const std::exception &e)
    {
        Lumen::DebugLog::Error("Unable to open user settings file for reading, {}", e.what());
    }
}

/// shutdown editor
void Editor::Impl::Shutdown()
{
    std::filesystem::path outFile = "Settings/User.settings";
    Lumen::DebugLog::Info("Editor::Impl::Shutdown saving {}", outFile.generic_string());

    Serialized::Type out;
    if (auto application = mApplication.lock())
    {
        if (auto engine = application->GetEngine().lock())
        {
            Engine::Settings engineSettings = engine->GetSettings();
            Serialized::Type outEngineSettings = {};
            outEngineSettings["PosX"] = engineSettings.mPosX;
            outEngineSettings["PosY"] = engineSettings.mPosY;
            outEngineSettings["Width"] = engineSettings.mWidth;
            outEngineSettings["Height"] = engineSettings.mHeight;
            outEngineSettings["Maximized"] = engineSettings.mIsMaximized;
            outEngineSettings["ImGuiIni"] = engineSettings.mImGuiIni;
            out["Engine"] = outEngineSettings;

            Serialized::Type outEditorSettings = {};
            outEditorSettings["Version"] = SettingsVersion;
            outEditorSettings[EditorHierarchy::Name()] = mEditorHierarchy->Visible();
            outEditorSettings[EditorInspector::Name()] = mEditorInspector->Visible();
            for (const EditorScenePtr &editorScene : mEditorScenes)
            {
                outEditorSettings[editorScene->Name()] = editorScene->Visible();
            }
            outEditorSettings[EditorGame::Name()] = mEditorGame->Visible();
            outEditorSettings[EditorContent::Name()] = mEditorContent->Visible();
            outEditorSettings[EditorLog::Name()] = mEditorLog->Visible();
            outEditorSettings["Theme"] = mEditorPreferences->GetTheme();
            outEditorSettings["MaximizeOnPlay"] = mEditorGame->IsMaximizeOnPlay();
            mEditorTools->Save(outEditorSettings);
            Serialized::Type views = Serialized::Type::array();
            for (const EditorScenePtr &editorScene : mEditorScenes)
            {
                Serialized::Type view;
                editorScene->Save(view);
                views.push_back(std::move(view));
            }
            outEditorSettings[sSceneViewsKey] = std::move(views);
            out["Editor"] = outEditorSettings;
        }
    }
    std::ofstream file(outFile);
    if (file.is_open())
    {
        file << out.dump(4);
        file.close();
    }
    else
    {
        Lumen::DebugLog::Error("Unable to open user settings file for writing, {}", outFile.generic_string());
    }

    // shut down any component that needs to cleanup before the engine is destroyed
    mEditorInspector->Shutdown();
    mEditorContent->Shutdown();
}

/// log callback
void Editor::Impl::LogCallback(DebugLog::LogLevel level, std::string_view message)
{
    mEditorLog->AddMessage(level, message);
}

/// editor first run
void Editor::Impl::FirstRun()
{
    // apply settings
    mEditorPreferences->Show(false);
    mEditorGridSnap->Show(false);
    mEditorHierarchy->Show(mSettings.hierarchy);
    mEditorInspector->Show(mSettings.inspector);
    for (size_t i = 0; i < ScenePanelCount; i++)
    {
        mEditorScenes[i]->Show(mSettings.scene[i]);
    }
    mEditorGame->Show(mSettings.game);
    mEditorGame->SetMaximizeOnPlay(mSettings.maximizeOnPlay);
    mEditorContent->Show(mSettings.content);
    mEditorLog->Show(mSettings.log);

    // apply theme
    Lumen::ApplicationPtr application;
    Lumen::EnginePtr engine;
    if (application = mApplication.lock())
    {
        engine = application->GetEngine().lock();
    }
    L_ASSERT(engine);
    mEditorPreferences->SetTheme(mSettings.theme, engine);
}

/// process asset changes
void Editor::Impl::ProcessAssetChanges(std::vector<AssetManager::AssetChange> &&assetBatch)
{
    mEditorContent->ProcessAssetChanges(std::move(assetBatch));
}

/// run editor
void Editor::Impl::Run()
{
    Lumen::ApplicationPtr application;
    Lumen::EnginePtr engine;
    if (application = mApplication.lock())
    {
        engine = application->GetEngine().lock();
    }
    L_ASSERT(engine);

    mViewport = ImGui::GetMainViewport();
    ImGui::SetCurrentViewport(nullptr, (ImGuiViewportP *)mViewport); // Set viewport explicitly so GetFrameHeight reacts to DPI changes

    // while the game plays with Maximize on Play only the game is drawn, over the work area; the dockspace is kept alive without being drawn, so its panels
    // stay docked where they were and come back as they were when the game stops
    const bool maximized = mEditorGame->IsMaximizeOnPlay() && IsPlaying() && (mDockSpaceId != 0);
    if (maximized)
    {
        ImGui::DockSpace(mDockSpaceId, ImVec2(0.f, 0.f), ImGuiDockNodeFlags_KeepAliveOnly);
    }
    else
    {
        mDockSpaceId = ImGui::DockSpaceOverViewport();
        mDockMainId = mDockSpaceId;
        if (mNeedLayoutSetup)
        {
            mNeedLayoutSetup = false;
            ApplyLayout(Layout::Default);
        }
    }

    RunToolShortcuts();
    RunEntityShortcuts();
    RunTopBar();
    if (maximized)
    {
        RunMaximizedGame(engine);
    }
    else
    {
        RunPanels(engine);
    }
    RunStatusBar();
    RunGameInput();
}

/// run every panel, docked in the dockspace or floating
void Editor::Impl::RunPanels(const Lumen::EnginePtr &engine)
{
    mEditorPreferences->Run(engine);
    mEditorGridSnap->Run();
    mEditorHierarchy->Run();
    mEditorInspector->Run();
    for (const EditorScenePtr &editorScene : mEditorScenes)
    {
        editorScene->Run(engine);
    }
    mEditorGame->Run(engine, false);
    mEditorContent->Run();
    mEditorLog->Run();
}

/// run only the game, maximized over the work area, no other panel is drawn and no Scene panel draws its view
void Editor::Impl::RunMaximizedGame(const Lumen::EnginePtr &engine)
{
    mEditorGame->Run(engine, true);
}

/// whether the game plays: running, paused or stepped
bool Editor::Impl::IsPlaying() const
{
    Lumen::ApplicationPtr application = mApplication.lock();
    const Application::State state = application ? application->GetState() : Application::State::Stopped;
    return (state == Application::State::Running) || (state == Application::State::Paused) || (state == Application::State::Stepping) ||
        (state == Application::State::Stepped);
}

/// arrange the panels in a layout and show the ones it uses
void Editor::Impl::ApplyLayout(Layout layout)
{
    // clear existing layout
    ImGui::DockBuilderRemoveNode(mDockMainId);

    // add the main node with DockSpace and PassthruCentralNode flags, allows to see the background behind the docking system if no window is docked there
    ImGui::DockBuilderAddNode(mDockMainId, ImGuiDockNodeFlags_DockSpace | ImGuiDockNodeFlags_PassthruCentralNode);
    ImGui::DockBuilderSetNodeSize(mDockMainId, mViewport->Size);

    // each split takes a part of what is left, mDockMainId itself gets updated to represent the remaining (Central) area; the node of each scene panel, the
    // panels a layout doesn't show are docked with the first, so they open there from the Window menu
    ImGuiID sceneIds[ScenePanelCount] = {};
    size_t shownScenes = 1;
    switch (layout)
    {
    case Layout::TwoWide:
    {
        // four columns of a sixth, three sixths, a sixth and a sixth of the width
        ImGuiID leftId;
        ImGuiID rightId;
        ImGuiID bottomId;
        ImGuiID dockId;
        ImGui::DockBuilderSplitNode(mDockMainId, ImGuiDir_Left, 1.f / 6.f, &leftId, &mDockMainId);
        ImGui::DockBuilderSplitNode(mDockMainId, ImGuiDir_Right, 1.f / 5.f, &rightId, &mDockMainId);
        ImGui::DockBuilderSplitNode(mDockMainId, ImGuiDir_Right, 1.f / 4.f, &dockId, &mDockMainId);
        ImGui::DockBuilderSplitNode(mDockMainId, ImGuiDir_Down, 0.5f, &bottomId, &mDockMainId);
        ImGui::DockBuilderDockWindow(EditorHierarchy::Name(), leftId);
        ImGui::DockBuilderDockWindow(EditorInspector::Name(), rightId);
        ImGui::DockBuilderDockWindow(EditorGame::Name(), bottomId);
        ImGui::DockBuilderDockWindow(EditorContent::Name(), dockId);
        ImGui::DockBuilderDockWindow(EditorLog::Name(), dockId);
        std::fill(std::begin(sceneIds), std::end(sceneIds), mDockMainId);
        break;
    }
    case Layout::Default:
    case Layout::FourSplit:
    {
        // the Content and the Log across the bottom, over them a sixth of the width on each side and four sixths in the middle
        ImGuiID downId;
        ImGuiID leftId;
        ImGuiID rightId;
        ImGui::DockBuilderSplitNode(mDockMainId, ImGuiDir_Down, 0.2f, &downId, &mDockMainId);
        ImGui::DockBuilderSplitNode(mDockMainId, ImGuiDir_Left, 1.f / 6.f, &leftId, &mDockMainId);
        ImGui::DockBuilderSplitNode(mDockMainId, ImGuiDir_Right, 1.f / 5.f, &rightId, &mDockMainId);
        ImGui::DockBuilderDockWindow(EditorHierarchy::Name(), leftId);
        ImGui::DockBuilderDockWindow(EditorInspector::Name(), rightId);
        ImGui::DockBuilderDockWindow(EditorContent::Name(), downId);
        ImGui::DockBuilderDockWindow(EditorLog::Name(), downId);
        if (layout == Layout::Default)
        {
            // the scene panels and the Game in tabs in the middle
            ImGui::DockBuilderDockWindow(EditorGame::Name(), mDockMainId);
            std::fill(std::begin(sceneIds), std::end(sceneIds), mDockMainId);
        }
        else
        {
            // the middle in a 2 by 2 grid: the Scene and Scene 2 at the top, Scene 3 and the Game at the bottom
            ImGuiID topRightId;
            ImGuiID bottomLeftId;
            ImGuiID bottomRightId;
            ImGui::DockBuilderSplitNode(mDockMainId, ImGuiDir_Down, 0.5f, &bottomLeftId, &mDockMainId);
            ImGui::DockBuilderSplitNode(mDockMainId, ImGuiDir_Right, 0.5f, &topRightId, &mDockMainId);
            ImGui::DockBuilderSplitNode(bottomLeftId, ImGuiDir_Right, 0.5f, &bottomRightId, &bottomLeftId);
            ImGui::DockBuilderDockWindow(EditorGame::Name(), bottomRightId);
            std::fill(std::begin(sceneIds), std::end(sceneIds), mDockMainId);
            sceneIds[1] = topRightId;
            sceneIds[2] = bottomLeftId;
            shownScenes = 3;
        }
        break;
    }
    }
    for (size_t i = 0; i < ScenePanelCount; i++)
    {
        ImGui::DockBuilderDockWindow(mEditorScenes[i]->Name(), sceneIds[i]);
    }

    ImGui::DockBuilderFinish(mDockMainId);

    mEditorPreferences->Show(false);
    mEditorGridSnap->Show(false);
    mEditorHierarchy->Show(true);
    mEditorInspector->Show(true);
    for (size_t i = 0; i < ScenePanelCount; i++)
    {
        mEditorScenes[i]->Show(i < shownScenes);
    }
    if (layout == Layout::FourSplit)
    {
        // the three scene panels look along the axes, orthographic: from above, from the front and from the side
        mEditorScenes[0]->SetViewMode(EditorScene::ViewMode::PositiveY);
        mEditorScenes[1]->SetViewMode(EditorScene::ViewMode::NegativeZ);
        mEditorScenes[2]->SetViewMode(EditorScene::ViewMode::PositiveX);
    }
    else if (mEditorScenes[0]->IsOrthographic())
    {
        // the other layouts look at the scene in perspective
        mEditorScenes[0]->SetViewMode(EditorScene::ViewMode::Perspective);
    }
    mEditorGame->Show(true);
    mEditorContent->Show(true);
    mEditorLog->Show(true);

    ImGui::SetWindowFocus(mEditorScenes.front()->Name());
}

/// whether the current scene can be saved: there is one and the game is stopped, a scene that plays has the state of the run, and it keeps
/// that state for one more frame after Stop, until its snapshot is restored
bool Editor::Impl::CanSave() const
{
    Lumen::ApplicationPtr application = mApplication.lock();
    return application && (application->GetState() == Application::State::Stopped) && !SceneManager::HasSnapshot() && SceneManager::CurrentScene();
}

/// save the project: what was changed in the asset the Inspector edits, and the current scene when it can be saved
void Editor::Impl::Save()
{
    mEditorInspector->Save();
    if (CanSave())
    {
        ScenePtr scene = SceneManager::CurrentScene();
        if (!scene->Save())
        {
            Lumen::DebugLog::Error("Unable to save scene {}", scene->Path().generic_string());
        }
    }
}

/// Q, W, E and R pick the Hand, Move, Rotate and Scale tools from anywhere in the editor, on the press of the key; not while the game has input, nor while a field takes text,
/// nor with Ctrl, Shift or Alt held, nor while the mouse flies or pans the camera of a Scene panel (W, E and Q move it then) or drags its gizmo
void Editor::Impl::RunToolShortcuts()
{
    if (Input::HasInput() || ImGui::GetIO().WantTextInput || (ImGui::GetIO().KeyMods != ImGuiMod_None))
    {
        return;
    }
    for (const EditorScenePtr &editorScene : mEditorScenes)
    {
        if (editorScene->IsMouseActive())
        {
            return;
        }
    }
    static constexpr ImGuiKey sKeys[static_cast<size_t>(EditorTools::Tool::Count)] = { ImGuiKey_Q, ImGuiKey_W, ImGuiKey_E, ImGuiKey_R };
    for (size_t tool = 0; tool < static_cast<size_t>(EditorTools::Tool::Count); tool++)
    {
        if (ImGui::IsKeyPressed(sKeys[tool], false))
        {
            mEditorTools->SetTool(static_cast<EditorTools::Tool>(tool));
        }
    }
}

/// Ctrl+D copies the selected entity and Delete destroys it, from any window; not while the game has input, nor while a field takes text, nor while the mouse flies or pans the camera
/// of a Scene panel or drags its gizmo
void Editor::Impl::RunEntityShortcuts()
{
    if (Input::HasInput() || ImGui::GetIO().WantTextInput || mSelection->GetEntity().expired())
    {
        return;
    }
    for (const EditorScenePtr &editorScene : mEditorScenes)
    {
        if (editorScene->IsMouseActive())
        {
            return;
        }
    }
    if (ImGui::Shortcut(ImGuiMod_Ctrl | ImGuiKey_D, ImGuiInputFlags_RouteGlobal))
    {
        DuplicateSelected();
    }
    else if ((ImGui::GetIO().KeyMods == ImGuiMod_None) && ImGui::IsKeyPressed(ImGuiKey_Delete, false))
    {
        DeleteSelected();
    }
}

/// let the game have input while it plays and the Game panel is focused, not while the mouse of a Scene panel flies or pans its camera (the right button
/// does not take the focus); Shift+F1 takes the focus from the Game panel; the navigation of ImGui with the keyboard and the gamepad is off while the game has
/// input, its keys and buttons are the game's
void Editor::Impl::RunGameInput()
{
    const bool playing = IsPlaying();
    ImGuiIO &io = ImGui::GetIO();
    if (Input::HasInput() && io.KeyShift && ImGui::IsKeyPressed(ImGuiKey_F1, false))
    {
        ImGui::SetWindowFocus(nullptr);
    }

    bool sceneMouse = false;
    for (const EditorScenePtr &editorScene : mEditorScenes)
    {
        sceneMouse = sceneMouse || editorScene->IsMouseActive();
    }
    Input::SetEnabled(playing && mEditorGame->IsFocused() && !sceneMouse);

    constexpr ImGuiConfigFlags navigation = ImGuiConfigFlags_NavEnableKeyboard | ImGuiConfigFlags_NavEnableGamepad;
    if (Input::HasInput())
    {
        io.ConfigFlags &= ~navigation;
    }
    else
    {
        io.ConfigFlags |= navigation;
    }
}

/// create an entity of a kind from the Entity menu
void Editor::Impl::CreateEntity(EditorCreate::Kind kind)
{
    if (ScenePtr scene = SceneManager::CurrentScene())
    {
        if (EntityPtr entity = EditorCreate::Create(*scene, kind, {}))
        {
            mSelection->Select(entity);
        }
    }
}

/// copy the selected entity and select the copy
void Editor::Impl::DuplicateSelected()
{
    ScenePtr scene = SceneManager::CurrentScene();
    if (EntityPtr copy = scene ? EditorCreate::Duplicate(*scene, mSelection->GetEntity().lock()) : nullptr)
    {
        mSelection->Select(copy);
    }
}

/// destroy the selected entity, the selection goes with it
void Editor::Impl::DeleteSelected()
{
    ScenePtr scene = SceneManager::CurrentScene();
    const EntityWeakPtr entity = mSelection->GetEntity();
    if (scene && !entity.expired())
    {
        mSelection->Clear();
        scene->DestroyEntity(entity);
    }
}

/// run top bar
void Editor::Impl::RunTopBar()
{
    // the shortcut of Project / Save, from any window, an asset that was changed is saved in any state of the game
    const bool canSave = CanSave() || mEditorInspector->Dirty();
    if (canSave && ImGui::Shortcut(ImGuiMod_Ctrl | ImGuiKey_S, ImGuiInputFlags_RouteGlobal))
    {
        Save();
    }

    // main menu bar
    float menuBarHeight = 0.f;
    if (ImGui::BeginMainMenuBar())
    {
        if (ImGui::BeginMenu("Project"))
        {
            if (ImGui::MenuItem("Revert")) {}
            if (ImGui::MenuItem("Save", "Ctrl+S", false, canSave))
            {
                Save();
            }
            ImGui::Separator();
            if (ImGui::MenuItem("Exit", "Alt+F4"))
            {
                if (auto application = mApplication.lock())
                {
                    application->Quit();
                }
            }
            ImGui::EndMenu();
        }
        if (ImGui::BeginMenu("Edit"))
        {
            if (ImGui::MenuItem(EditorPreferences::Name()))
            {
                mEditorPreferences->Show(true);
                ImGui::SetWindowFocus(EditorPreferences::Name());
            }
            if (ImGui::MenuItem(EditorGridSnap::Name()))
            {
                mEditorGridSnap->Show(true);
                ImGui::SetWindowFocus(EditorGridSnap::Name());
            }
            ImGui::EndMenu();
        }
        if (ImGui::BeginMenu("Entity"))
        {
            // what the Create menu makes is a root at the origin, the menu of an entity in the Hierarchy creates its children
            ImGui::BeginDisabled(!SceneManager::CurrentScene());
            const EditorCreate::Kind kind = EditorCreate::RunMenu();
            ImGui::EndDisabled();
            if (kind != EditorCreate::Kind::None)
            {
                CreateEntity(kind);
            }
            ImGui::Separator();
            const bool selected = !mSelection->GetEntity().expired();
            if (ImGui::MenuItem("Duplicate", "Ctrl+D", false, selected))
            {
                DuplicateSelected();
            }
            if (ImGui::MenuItem("Delete", "Del", false, selected))
            {
                DeleteSelected();
            }
            ImGui::EndMenu();
        }
        if (ImGui::BeginMenu("Window"))
        {
            if (ImGui::BeginMenu("Layouts"))
            {
                if (ImGui::MenuItem("Default"))
                {
                    ApplyLayout(Layout::Default);
                }
                if (ImGui::MenuItem("2 Wide"))
                {
                    ApplyLayout(Layout::TwoWide);
                }
                if (ImGui::MenuItem("4 Split"))
                {
                    ApplyLayout(Layout::FourSplit);
                }
                ImGui::EndMenu();
            }
            ImGui::Separator();
            if (ImGui::MenuItem(EditorHierarchy::Name()))
            {
                mEditorHierarchy->Show(true);
                ImGui::SetWindowFocus(EditorHierarchy::Name());
            }
            if (ImGui::MenuItem(EditorInspector::Name()))
            {
                mEditorInspector->Show(true);
                ImGui::SetWindowFocus(EditorInspector::Name());
            }
            for (const EditorScenePtr &editorScene : mEditorScenes)
            {
                if (ImGui::MenuItem(editorScene->Name()))
                {
                    editorScene->Show(true);
                    ImGui::SetWindowFocus(editorScene->Name());
                }
            }
            if (ImGui::MenuItem(EditorGame::Name()))
            {
                mEditorGame->Show(true);
                ImGui::SetWindowFocus(EditorGame::Name());
            }
            if (ImGui::MenuItem(EditorContent::Name()))
            {
                mEditorContent->Show(true);
                ImGui::SetWindowFocus(EditorContent::Name());
            }
            if (ImGui::MenuItem(EditorLog::Name()))
            {
                mEditorLog->Show(true);
                ImGui::SetWindowFocus(EditorLog::Name());
            }
            ImGui::EndMenu();
        }
        menuBarHeight = ImGui::GetCurrentWindow()->MenuBarHeight;
        ImGui::EndMainMenuBar();
    }

    // toolbar
    const float toolbarHeight = ImGuiLib::gMaterialIconsFontSize * 3.f;
    ImGui::PushFont(Lumen::ImGuiLib::gMaterialIconsFont, 0.f);
    ImGui::BeginViewportSideBar("ToolBar", mViewport, ImGuiDir_Up, toolbarHeight, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoSavedSettings);
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(ImGuiLib::gMaterialIconsFontSize * 0.125f, 0.f));
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(ImGuiLib::gMaterialIconsFontSize * 0.75f, ImGuiLib::gMaterialIconsFontSize - 10.f));
    ImGui::SetCursorPosY((toolbarHeight - ImGui::GetFrameHeight()) * 0.5f);

    // calculate total width of the center buttons
    float playWidth = ImGui::CalcTextSize(MATERIAL_ICONS_PLAY).x + ImGui::GetStyle().FramePadding.x * 2.f;
    float pauseWidth = ImGui::CalcTextSize(MATERIAL_ICONS_PAUSE).x + ImGui::GetStyle().FramePadding.x * 2.f;
    float stepWidth = ImGui::CalcTextSize(MATERIAL_ICONS_STEP).x + ImGui::GetStyle().FramePadding.x * 2.f;
    float totalGroupWidth = playWidth + ImGui::GetStyle().ItemSpacing.x + pauseWidth + ImGui::GetStyle().ItemSpacing.x + stepWidth - ImGui::GetStyle().WindowPadding.x * 2.f;
    float centerX = (ImGui::GetContentRegionAvail().x - totalGroupWidth) * 0.5f;

    // the tools of the Scene panels, one of them is picked and shown pressed, the corners of the first and the last are rounded
    const auto toolButton = [this](const char *icon, EditorTools::Tool tool, ImDrawFlags corners)
    {
        const bool picked = mEditorTools->GetTool() == tool;
        if (picked)
        {
            ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyle().Colors[ImGuiCol_ButtonActive]);
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImGui::GetStyle().Colors[ImGuiCol_ButtonActive]);
        }
        if ((corners == ImDrawFlags_None) ? ImGui::Button(icon) : ImGuiLib::Button(icon, 5.f, corners))
        {
            mEditorTools->SetTool(tool);
        }
        if (picked)
        {
            ImGui::PopStyleColor(2);
        }
    };
    toolButton(MATERIAL_ICONS_HAND, EditorTools::Tool::Hand, ImDrawFlags_RoundCornersLeft);
    ImGui::SameLine();
    toolButton(MATERIAL_ICONS_MOVE, EditorTools::Tool::Move, ImDrawFlags_None);
    ImGui::SameLine();
    toolButton(MATERIAL_ICONS_ROTATE, EditorTools::Tool::Rotate, ImDrawFlags_None);
    ImGui::SameLine();
    toolButton(MATERIAL_ICONS_SCALE, EditorTools::Tool::Scale, ImDrawFlags_RoundCornersRight);
    ImGui::SameLine(0.f, ImGuiLib::gMaterialIconsFontSize * 0.5f);

    // transform space toggle, as wide as its longest label so it does not change size
    const float spaceWidth = ImMax(ImGui::CalcTextSize("Global").x, ImGui::CalcTextSize("Local").x) + ImGui::GetStyle().FramePadding.x * 2.f;
    if (ImGuiLib::Button(mEditorTools->IsGlobal() ? "Global" : "Local", 5.f, ImDrawFlags_RoundCornersAll, ImVec2(spaceWidth, 0.f)))
    {
        mEditorTools->SetGlobal(!mEditorTools->IsGlobal());
    }
    ImGui::SameLine(0.f, ImGuiLib::gMaterialIconsFontSize * 0.5f);

    // grid snap toggle, shown pressed while it is on
    const bool gridSnap = mEditorTools->IsSnapping();
    if (gridSnap)
    {
        ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyle().Colors[ImGuiCol_ButtonActive]);
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImGui::GetStyle().Colors[ImGuiCol_ButtonActive]);
    }
    if (ImGuiLib::Button(MATERIAL_ICONS_GRID_SNAP, 5.f, ImDrawFlags_RoundCornersAll))
    {
        mEditorTools->SetSnapping(!gridSnap);
    }
    if (gridSnap)
    {
        ImGui::PopStyleColor(2);
    }
    ImGui::SameLine();

    // center buttons
    if (auto application = mApplication.lock())
    {
        ImGui::SetCursorPosX(centerX);
        Application::State state = application->GetState();
        bool started = (state == Application::State::Running) || (state == Application::State::Stepped);
        bool paused = state == Application::State::Paused;
        if (started)
        {
            ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyle().Colors[ImGuiCol_ButtonActive]);
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImGui::GetStyle().Colors[ImGuiCol_ButtonActive]);
        }
        if (ImGuiLib::Button(MATERIAL_ICONS_PLAY, 5.f, ImDrawFlags_RoundCornersLeft))
        {
            if (started)
            {
                if (paused)
                {
                    application->Pause();
                }
                application->Stop();
            }
            else
            {
                // the game takes the keys from the start, as its panel is focused
                application->Start();
                mEditorGame->Show(true);
                ImGui::SetWindowFocus(EditorGame::Name());
            }
        }
        if (started)
        {
            ImGui::PopStyleColor(2);
        }
        ImGui::SameLine();
        if (paused)
        {
            ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyle().Colors[ImGuiCol_ButtonActive]);
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImGui::GetStyle().Colors[ImGuiCol_ButtonActive]);
        }
        if (ImGui::Button(MATERIAL_ICONS_PAUSE))
        {
            application->Pause();
        }
        if (paused)
        {
            ImGui::PopStyleColor(2);
        }
        ImGui::SameLine();

        bool canStep = started;
        ImGui::BeginDisabled(!canStep);
        if (ImGuiLib::Button(MATERIAL_ICONS_STEP, 5.f, ImDrawFlags_RoundCornersRight))
        {
            application->Step();
        }
        ImGui::EndDisabled();
        ImGui::SameLine();
    }

    ImGui::PopStyleVar(2);
    ImGui::End();
    ImGui::PopFont();
}

/// run status bar
void Editor::Impl::RunStatusBar()
{
    ImGui::BeginViewportSideBar("StatusBar", mViewport, ImGuiDir_Down, ImGui::GetFrameHeight(), ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_MenuBar);
    ImGui::BeginMenuBar();
    mEditorLog->PrintStatus();
    ImGui::EndMenuBar();
    ImGui::End();
}

//==============================================================================================================================================================================

/// constructs editor
Editor::Editor(const ApplicationWeakPtr &application) : mImpl(Editor::Impl::MakeUniquePtr(application)) {}

/// virtual destructor
Editor::~Editor() = default;

/// creates a smart pointer version of the editor
EditorPtr Editor::MakePtr(const ApplicationWeakPtr &application)
{
    return EditorPtr(new Editor(application));
}

/// initialize editor
void Editor::Initialize()
{
    mImpl->Initialize();
}

/// shutdown editor
void Editor::Shutdown()
{
    mImpl->Shutdown();
}

/// editor first run
void Editor::FirstRun()
{
    mImpl->FirstRun();
}

/// process asset changes
void Editor::ProcessAssetChanges(std::vector<AssetManager::AssetChange> &&assetBatch)
{
    mImpl->ProcessAssetChanges(std::move(assetBatch));
}

/// run editor
void Editor::Run()
{
    mImpl->Run();
}

/// get the selection of the editor
EditorSelectionPtr Editor::GetSelection() const
{
    return mImpl->mSelection;
}

/// number of Scene panels
size_t Editor::GetScenePanelCount() const
{
    return mImpl->mEditorScenes.size();
}

/// get a Scene panel by its index, nothing past the last
EditorScenePtr Editor::GetScenePanel(size_t index) const
{
    return (index < mImpl->mEditorScenes.size()) ? mImpl->mEditorScenes[index] : nullptr;
}
#endif
