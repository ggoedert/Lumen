//==============================================================================================================================================================================
/// \file
/// \brief     Editor Game
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================
#ifdef EDITOR

#include "lEditorGame.h"
#include "lImGuiLib.h"
#include "lEngine.h"
#include "lInput.h"

using namespace Lumen;

/// EditorGame::Impl class
class EditorGame::Impl
{
    CLASS_NO_COPY_MOVE(Impl);
    CLASS_PTR_UNIQUEMAKER(Impl);

public:
    /// constructs editor game
    explicit Impl() : mWindowOpen(true) {}

    /// destructor
    ~Impl() = default;

    /// editor game dialog name
    static const char *Name()
    {
        return sName;
    }

    /// run editor game, docked like any panel, or maximized over the work area of the main viewport, where the panels are, in a window of its own
    void Run(Lumen::EnginePtr engine, bool maximized)
    {
        mFocused = false;
        const bool appearing = maximized && !mWasMaximized;
        mWasMaximized = maximized;
        if (maximized)
        {
            // the window covers the work area, under the menu, the toolbar and the status bar, it can't be moved, resized, closed or docked
            const ImGuiViewport *viewport = ImGui::GetMainViewport();
            ImGui::SetNextWindowPos(viewport->WorkPos);
            ImGui::SetNextWindowSize(viewport->WorkSize);
            ImGui::SetNextWindowViewport(viewport->ID);
            constexpr ImGuiWindowFlags flags = ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoDocking |
                ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing;
            if (ImGui::Begin(sMaximizedName, nullptr, flags))
            {
                // the game had the focus of the panel it leaves, the maximized window takes it
                if (appearing)
                {
                    ImGui::SetWindowFocus();
                }
                RunContent(engine);
            }
            ImGui::End();
        }
        else if (mWindowOpen)
        {
            if (!ImGui::Begin(sName, &mWindowOpen, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoFocusOnAppearing))
            {
                ImGui::End();
                return;
            }
            RunContent(engine);
            ImGui::End();
        }
    }

    /// return editor game window visibility
    bool Visible()
    {
        return mWindowOpen;
    }

    /// set editor game window visibility
    void Show(bool visible)
    {
        mWindowOpen = visible;
    }

    /// whether the game is shown maximized while it plays
    bool IsMaximizeOnPlay() const
    {
        return mMaximizeOnPlay;
    }

    /// set whether the game is shown maximized while it plays
    void SetMaximizeOnPlay(bool maximize)
    {
        mMaximizeOnPlay = maximize;
    }

    /// whether the panel is focused and its view is drawn
    bool IsFocused() const
    {
        return mFocused;
    }

private:
    /// the toolbar and the view of the game, in the current window
    void RunContent(const Lumen::EnginePtr &engine)
    {
        // the Maximize on Play toggle, out of the reach of the keyboard and the gamepad: their keys and buttons are the game's while the panel is focused
        ImGui::PushItemFlag(ImGuiItemFlags_NoTabStop | ImGuiItemFlags_NoNav, true);
        const bool maximize = mMaximizeOnPlay;
        if (maximize)
        {
            ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyle().Colors[ImGuiCol_ButtonActive]);
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImGui::GetStyle().Colors[ImGuiCol_ButtonActive]);
        }
        if (ImGui::Button("Maximize on Play"))
        {
            mMaximizeOnPlay = !mMaximizeOnPlay;
        }
        if (maximize)
        {
            ImGui::PopStyleColor(2);
        }
        ImGui::PopItemFlag();

        // draw the view of the game in the remaining space, the game posts the camera it is drawn from
        ImVec2 viewportPanelSize = ImGui::GetContentRegionAvail();
        engine->SetRenderViewSize(Engine::cGameView, { static_cast<int>(viewportPanelSize.x), static_cast<int>(viewportPanelSize.y) });

        // a view has nothing to show before it was drawn once, its target is created when the frame is drawn, after this
        if (const qword handle = engine->GetRenderViewHandle(Engine::cGameView))
        {
            ImGui::Image(handle, viewportPanelSize);
        }
        else
        {
            ImGui::Dummy(viewportPanelSize);
        }

        // the image is the view of the game for the input, in the pixels of the screen as ImGui places its windows with viewports, and a locked cursor
        // is hidden over it
        const ImVec2 viewOrigin = ImGui::GetItemRectMin();
        Input::SetView({ viewOrigin.x, viewOrigin.y }, { viewportPanelSize.x, viewportPanelSize.y });
        mFocused = ImGui::IsWindowFocused();
        if (Input::IsCursorLockActive())
        {
            ImGui::SetMouseCursor(ImGuiMouseCursor_None);
        }
    }

    /// editor game dialog name
    inline static const char *sName = "Game";

    /// name of the window of the game while it is maximized, titled like the panel, a window of its own that is never docked
    inline static const char *sMaximizedName = "Game##Maximized";

    /// whether the game is shown maximized while it plays
    bool mMaximizeOnPlay = false;

    /// whether the game was maximized in the last frame, the maximized window takes the focus when it appears
    bool mWasMaximized = false;

    /// window open
    bool mWindowOpen;

    /// whether the panel is focused and its view is drawn
    bool mFocused = false;
};

//==============================================================================================================================================================================

/// constructs editor game
EditorGame::EditorGame() : mImpl(EditorGame::Impl::MakeUniquePtr()) {}

/// destructor
EditorGame::~EditorGame() = default;

/// creates a smart pointer version of the editor game
EditorGamePtr EditorGame::MakePtr()
{
    return EditorGamePtr(new EditorGame());
}

/// editor game dialog name
const char *EditorGame::Name()
{
    return Impl::Name();
}

/// run editor game, docked like any panel, or maximized over the work area of the main viewport
void EditorGame::Run(Lumen::EnginePtr engine, bool maximized)
{
    mImpl->Run(engine, maximized);
}

/// whether the game is shown maximized while it plays
bool EditorGame::IsMaximizeOnPlay() const
{
    return mImpl->IsMaximizeOnPlay();
}

/// set whether the game is shown maximized while it plays
void EditorGame::SetMaximizeOnPlay(bool maximize)
{
    mImpl->SetMaximizeOnPlay(maximize);
}

/// return editor game window visibility
bool EditorGame::Visible()
{
    return mImpl->Visible();
}

/// set editor game window visibility
void EditorGame::Show(bool visible)
{
    mImpl->Show(visible);
}

/// whether the panel is focused and its view is drawn
bool EditorGame::IsFocused() const
{
    return mImpl->IsFocused();
}
#endif
