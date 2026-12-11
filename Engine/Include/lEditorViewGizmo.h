//==============================================================================================================================================================================
/// \file
/// \brief     Editor View Gizmo interface
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================
#pragma once
#ifdef EDITOR

#include "lDefs.h"
#include "lMath.h"

/// Lumen namespace
namespace Lumen
{
    CLASS_PTR_DEF(EditorViewGizmo);

    /// EditorViewGizmo class, the navigation gizmo in the top right corner of the view of a Scene panel: the axes of the world as the camera sees them, arrows
    /// labeled X, Y and Z, the negative axes as labels alone, -X, -Y and -Z, opposite them, and under them a button that switches between perspective and
    /// orthographic; a click on an arrow or a negative label asks for the view from its tip
    class EditorViewGizmo
    {
        CLASS_NO_COPY_MOVE(EditorViewGizmo);

    public:
        /// what a click on the gizmo asks for
        enum class Click
        {
            None,          ///< nothing was clicked
            AxisX,         ///< the X arrow, the view from +X
            AxisY,         ///< the Y arrow, the view from +Y
            AxisZ,         ///< the Z arrow, the view from +Z
            AxisNegativeX, ///< the label of -X, the view from -X
            AxisNegativeY, ///< the label of -Y, the view from -Y
            AxisNegativeZ, ///< the label of -Z, the view from -Z
            Toggle         ///< the button, perspective to orthographic or back
        };

        /// destructor
        ~EditorViewGizmo();

        /// creates a smart pointer version of the editor view gizmo
        static EditorViewGizmoPtr MakePtr();

        /// find what the mouse is over in a view, its top left corner and size in pixels, seen from a camera, its world matrix, perspective or orthographic: in
        /// perspective the three arrows are shown, in orthographic the two across the view; hovered tells the mouse is over the view; returns what a left press
        /// clicked, the gizmo then takes the mouse until it is released
        Click Pick(const Math::Vector2 &viewOrigin, const Math::Vector2 &viewSize, const Math::Matrix44 &cameraWorld, bool orthographic, bool hovered);

        /// draw the gizmo over the view of the current panel, for the camera as it is now, the view is the one of the last pick
        void Draw(const Math::Matrix44 &cameraWorld, bool orthographic) const;

        /// whether the mouse is over the gizmo or holds a press on it, the rest of the view does not take the mouse then
        [[nodiscard]] bool IsHovered() const;

        /// forget the mouse
        void Stop();

    protected:
        /// constructs editor view gizmo
        explicit EditorViewGizmo();

    private:
        /// private implementation
        CLASS_PIMPL_DEF(Impl);
    };
}
#endif
