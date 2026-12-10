//==============================================================================================================================================================================
/// \file
/// \brief     Editor Tools
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================
#ifdef EDITOR

#include "lEditorTools.h"

/// \cond
#include <algorithm>
/// \endcond

using namespace Lumen;

/// EditorTools::Impl class
class EditorTools::Impl
{
    CLASS_NO_COPY_MOVE(Impl);
    CLASS_PTR_UNIQUEMAKER(Impl);

public:
    /// constructs editor tools
    explicit Impl() = default;

    /// destructor
    ~Impl() = default;

    /// read the tools from the editor settings, a missing or invalid value keeps its default
    void Load(const Serialized::Type &settings)
    {
        const auto readBool = [&settings](const char *key, bool &value)
        {
            if (settings.contains(key) && settings[key].is_boolean())
            {
                value = settings[key].get<bool>();
            }
        };
        const auto readStep = [&settings](const char *key, float &value)
        {
            if (settings.contains(key) && settings[key].is_number())
            {
                value = std::max(settings[key].get<float>(), cMinStep);
            }
        };
        if (settings.contains(sToolKey) && settings[sToolKey].is_number_integer())
        {
            const int tool = settings[sToolKey].get<int>();
            if ((tool >= 0) && (tool < static_cast<int>(Tool::Count)))
            {
                mTool = static_cast<Tool>(tool);
            }
        }
        readBool(sGlobalKey, mGlobal);
        readBool(sSnapKey, mSnapping);
        readBool(sGridKey, mGrid);
        readStep(sMoveStepKey, mMoveStep);
        readStep(sRotateStepKey, mRotateStep);
        readStep(sScaleStepKey, mScaleStep);
    }

    /// write the tools to the editor settings
    void Save(Serialized::Type &settings) const
    {
        settings[sToolKey] = static_cast<int>(mTool);
        settings[sGlobalKey] = mGlobal;
        settings[sSnapKey] = mSnapping;
        settings[sGridKey] = mGrid;
        settings[sMoveStepKey] = mMoveStep;
        settings[sRotateStepKey] = mRotateStep;
        settings[sScaleStepKey] = mScaleStep;
    }

    /// key of the tool in the settings
    inline static const char *sToolKey = "Tool";

    /// key of global or local in the settings
    inline static const char *sGlobalKey = "Global";

    /// key of the snapping in the settings
    inline static const char *sSnapKey = "Snap";

    /// key of the visibility of the grid in the settings
    inline static const char *sGridKey = "Grid";

    /// key of the move step in the settings
    inline static const char *sMoveStepKey = "MoveSnap";

    /// key of the rotate step in the settings
    inline static const char *sRotateStepKey = "RotateSnap";

    /// key of the scale step in the settings
    inline static const char *sScaleStepKey = "ScaleSnap";

    /// tool of the Scene panels
    Tool mTool = Tool::Move;

    /// the gizmo uses the world axes
    bool mGlobal = true;

    /// the gizmo snaps
    bool mSnapping = false;

    /// the Scene panels draw the grid on the ground
    bool mGrid = true;

    /// move step
    float mMoveStep = 1.f;

    /// rotate step, in degrees
    float mRotateStep = 15.f;

    /// scale step
    float mScaleStep = 0.1f;
};

//==============================================================================================================================================================================

/// constructs editor tools
EditorTools::EditorTools() : mImpl(EditorTools::Impl::MakeUniquePtr()) {}

/// destructor
EditorTools::~EditorTools() = default;

/// creates a smart pointer version of the editor tools
EditorToolsPtr EditorTools::MakePtr()
{
    return EditorToolsPtr(new EditorTools());
}

/// get the tool
EditorTools::Tool EditorTools::GetTool() const
{
    return mImpl->mTool;
}

/// set the tool
void EditorTools::SetTool(Tool tool)
{
    if ((tool >= Tool::Hand) && (tool < Tool::Count))
    {
        mImpl->mTool = tool;
    }
}

/// whether the gizmo uses the world axes (global) instead of the axes of the selected entity (local)
bool EditorTools::IsGlobal() const
{
    return mImpl->mGlobal;
}

/// set whether the gizmo uses the world axes
void EditorTools::SetGlobal(bool global)
{
    mImpl->mGlobal = global;
}

/// whether the gizmo snaps
bool EditorTools::IsSnapping() const
{
    return mImpl->mSnapping;
}

/// set whether the gizmo snaps
void EditorTools::SetSnapping(bool snapping)
{
    mImpl->mSnapping = snapping;
}

/// whether the Scene panels draw the grid
bool EditorTools::IsGridVisible() const
{
    return mImpl->mGrid;
}

/// set whether the Scene panels draw the grid
void EditorTools::SetGridVisible(bool visible)
{
    mImpl->mGrid = visible;
}

/// get the move step, the size of a cell of the grid
float EditorTools::GetMoveStep() const
{
    return mImpl->mMoveStep;
}

/// set the move step, no smaller than cMinStep
void EditorTools::SetMoveStep(float step)
{
    mImpl->mMoveStep = std::max(step, cMinStep);
}

/// get the rotate step, in degrees
float EditorTools::GetRotateStep() const
{
    return mImpl->mRotateStep;
}

/// set the rotate step, in degrees, no smaller than cMinStep
void EditorTools::SetRotateStep(float step)
{
    mImpl->mRotateStep = std::max(step, cMinStep);
}

/// get the scale step, a change of the scale factor
float EditorTools::GetScaleStep() const
{
    return mImpl->mScaleStep;
}

/// set the scale step, no smaller than cMinStep
void EditorTools::SetScaleStep(float step)
{
    mImpl->mScaleStep = std::max(step, cMinStep);
}

/// read the tools from the editor settings, a missing or invalid value keeps its default
void EditorTools::Load(const Serialized::Type &settings)
{
    mImpl->Load(settings);
}

/// write the tools to the editor settings
void EditorTools::Save(Serialized::Type &settings) const
{
    mImpl->Save(settings);
}
#endif
