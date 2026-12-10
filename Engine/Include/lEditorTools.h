//==============================================================================================================================================================================
/// \file
/// \brief     Editor Tools interface
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================
#pragma once
#ifdef EDITOR

#include "lDefs.h"
#include "lSerializedData.h"

/// Lumen namespace
namespace Lumen
{
    CLASS_PTR_DEF(EditorTools);

    /// EditorTools class, the tool the Scene panels use on the selected entity and how it works: its axes, global or local, and its snapping;
    /// the editor makes one, the toolbar, the Scene panels and the Grid and Snapping dialog share it
    class EditorTools
    {
        CLASS_NO_COPY_MOVE(EditorTools);

    public:
        /// tool of the Scene panels
        enum class Tool
        {
            Hand,   ///< a left drag pans the camera, no gizmo
            Move,   ///< the gizmo moves the selected entity
            Rotate, ///< the gizmo rotates the selected entity
            Scale,  ///< the gizmo scales the selected entity
            Count   ///< number of tools
        };

        /// smallest snap step
        inline static constexpr float cMinStep = 0.001f;

        /// destructor
        ~EditorTools();

        /// creates a smart pointer version of the editor tools
        static EditorToolsPtr MakePtr();

        /// get the tool
        [[nodiscard]] Tool GetTool() const;

        /// set the tool
        void SetTool(Tool tool);

        /// whether the gizmo uses the world axes (global) instead of the axes of the selected entity (local)
        [[nodiscard]] bool IsGlobal() const;

        /// set whether the gizmo uses the world axes
        void SetGlobal(bool global);

        /// whether the gizmo snaps
        [[nodiscard]] bool IsSnapping() const;

        /// set whether the gizmo snaps
        void SetSnapping(bool snapping);

        /// whether the Scene panels draw the grid on the ground, the plane y = 0, its cells of the move step
        [[nodiscard]] bool IsGridVisible() const;

        /// set whether the Scene panels draw the grid
        void SetGridVisible(bool visible);

        /// get the move step, the size of a cell of the grid
        [[nodiscard]] float GetMoveStep() const;

        /// set the move step, no smaller than cMinStep
        void SetMoveStep(float step);

        /// get the rotate step, in degrees
        [[nodiscard]] float GetRotateStep() const;

        /// set the rotate step, in degrees, no smaller than cMinStep
        void SetRotateStep(float step);

        /// get the scale step, a change of the scale factor
        [[nodiscard]] float GetScaleStep() const;

        /// set the scale step, no smaller than cMinStep
        void SetScaleStep(float step);

        /// read the tools from the editor settings, a missing or invalid value keeps its default
        void Load(const Serialized::Type &settings);

        /// write the tools to the editor settings
        void Save(Serialized::Type &settings) const;

    protected:
        /// constructs editor tools
        explicit EditorTools();

    private:
        /// private implementation
        CLASS_PIMPL_DEF(Impl);
    };
}
#endif
