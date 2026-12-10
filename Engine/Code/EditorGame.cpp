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

    /// run editor game
    void Run(Lumen::EnginePtr engine)
    {
        mFocused = false;
        if (mWindowOpen)
        {
            if (!ImGui::Begin(sName, &mWindowOpen, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoFocusOnAppearing))
            {
                ImGui::End();
                return;
            }

            // combo box to switch render targets
            static int currentRenderTarget = 0; // 0 - RenderTexture / 1 - DepthStencil
            const char *renderTargets[] = { "RenderTexture", "DepthStencil" };

            // calc the width required by the combo box
            float maxWidth = 0;
            for (int i = 0; i < IM_ARRAYSIZE(renderTargets); i++)
            {
                float width = ImGui::CalcTextSize(renderTargets[i]).x;
                if (width > maxWidth) maxWidth = width;
            }
            float totalWidth = maxWidth + ImGui::GetStyle().FramePadding.x * 2.0f + ImGui::GetFrameHeight();

            // draw the combo box, out of the reach of the keyboard and the gamepad: their keys and buttons are the game's while the panel is focused
            ImGui::SetNextItemWidth(totalWidth);
            ImGui::PushItemFlag(ImGuiItemFlags_NoTabStop | ImGuiItemFlags_NoNav, true);
            if (ImGui::Combo("##RenderTarget", &currentRenderTarget, renderTargets, IM_ARRAYSIZE(renderTargets))) {}
            ImGui::PopItemFlag();

            // draw the view of the game in the remaining space, the game posts the camera it is drawn from
            ImVec2 viewportPanelSize = ImGui::GetContentRegionAvail();
            engine->SetRenderViewSize(Engine::cGameView, { static_cast<int>(viewportPanelSize.x), static_cast<int>(viewportPanelSize.y) });

            // a view has nothing to show before it was drawn once, its target is created when the frame is drawn, after this
            if (const qword handle = engine->GetRenderViewHandle(Engine::cGameView, currentRenderTarget == 1))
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

    /// whether the panel is focused and its view is drawn
    bool IsFocused() const
    {
        return mFocused;
    }

private:
    /// editor game dialog name
    inline static const char *sName = "Game";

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

/// run editor game
void EditorGame::Run(Lumen::EnginePtr engine)
{
    mImpl->Run(engine);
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
