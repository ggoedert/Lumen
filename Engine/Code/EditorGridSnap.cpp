//==============================================================================================================================================================================
/// \file
/// \brief     Editor Grid and Snapping
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================
#ifdef EDITOR

#include "lEditorGridSnap.h"
#include "lEditorTools.h"
#include "lImGuiLib.h"

using namespace Lumen;

/// EditorGridSnap::Impl class
class EditorGridSnap::Impl
{
    CLASS_NO_DEFAULT_CTOR(Impl);
    CLASS_NO_COPY_MOVE(Impl);
    CLASS_PTR_UNIQUEMAKER(Impl);

public:
    /// constructs editor grid and snapping dialog
    explicit Impl(const EditorToolsPtr &tools) : mTools(tools), mWindowOpen(false) {}

    /// destructor
    ~Impl() = default;

    /// editor grid and snapping dialog name
    static const char *Name()
    {
        return sName;
    }

    /// run editor grid and snapping dialog: the snap toggle, the same as the one of the toolbar, and the steps, none smaller than EditorTools::cMinStep
    void Run()
    {
        if (!mWindowOpen)
        {
            return;
        }
        // the first size fits the fields at any scale of the display
        ImGui::SetNextWindowSize(ImVec2(ImGui::GetFontSize() * 24.f, ImGui::GetFrameHeightWithSpacing() * 9.f), ImGuiCond_FirstUseEver);
        if (!ImGui::Begin(sName, &mWindowOpen, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoFocusOnAppearing))
        {
            ImGui::End();
            return;
        }
        ImGui::PushItemWidth(ImGui::GetWindowWidth() * 0.5f);
        ImGui::SeparatorText("Grid");
        bool grid = mTools->IsGridVisible();
        if (ImGui::Checkbox("Show Grid", &grid))
        {
            mTools->SetGridVisible(grid);
        }
        ImGui::SetItemTooltip("The grid on the ground of the Scene panels, its cells have the size of the move step");
        ImGui::SeparatorText("Snapping");
        bool snapping = mTools->IsSnapping();
        if (ImGui::Checkbox("Snap", &snapping))
        {
            mTools->SetSnapping(snapping);
        }
        ImGui::SetItemTooltip("Hold Ctrl while dragging the gizmo to do the opposite");
        const auto stepField = [](const char *label, float step, float speed, const char *format, auto set)
        {
            if (ImGui::DragFloat(label, &step, speed, EditorTools::cMinStep, sMaxStep, format, ImGuiSliderFlags_AlwaysClamp))
            {
                set(step);
            }
        };
        stepField("Move", mTools->GetMoveStep(), 0.01f, "%.3f", [this](float step) { mTools->SetMoveStep(step); });
        ImGui::SetItemTooltip("With Global, the position lands on a grid of this size; with Local, it moves in steps of this size");
        stepField("Rotate", mTools->GetRotateStep(), 0.5f, "%.1f deg", [this](float step) { mTools->SetRotateStep(step); });
        stepField("Scale", mTools->GetScaleStep(), 0.01f, "%.3f", [this](float step) { mTools->SetScaleStep(step); });
        ImGui::PopItemWidth();
        ImGui::End();
    }

    /// return editor grid and snapping window visibility
    bool Visible()
    {
        return mWindowOpen;
    }

    /// set editor grid and snapping window visibility
    void Show(bool visible)
    {
        mWindowOpen = visible;
    }

private:
    /// editor grid and snapping dialog name
    inline static const char *sName = "Grid and Snapping";

    /// largest step a field takes
    inline static constexpr float sMaxStep = 1000.f;

    /// tools of the editor
    EditorToolsPtr mTools;

    /// window open
    bool mWindowOpen;
};

//==============================================================================================================================================================================

/// constructs editor grid and snapping dialog
EditorGridSnap::EditorGridSnap(const EditorToolsPtr &tools) : mImpl(EditorGridSnap::Impl::MakeUniquePtr(tools)) {}

/// destructor
EditorGridSnap::~EditorGridSnap() = default;

/// creates a smart pointer version of the editor grid and snapping dialog
EditorGridSnapPtr EditorGridSnap::MakePtr(const EditorToolsPtr &tools)
{
    return EditorGridSnapPtr(new EditorGridSnap(tools));
}

/// editor grid and snapping dialog name
const char *EditorGridSnap::Name()
{
    return Impl::Name();
}

/// run editor grid and snapping dialog
void EditorGridSnap::Run()
{
    mImpl->Run();
}

/// return editor grid and snapping window visibility
bool EditorGridSnap::Visible()
{
    return mImpl->Visible();
}

/// set editor grid and snapping window visibility
void EditorGridSnap::Show(bool visible)
{
    mImpl->Show(visible);
}
#endif
