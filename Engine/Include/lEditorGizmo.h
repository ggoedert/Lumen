//==============================================================================================================================================================================
/// \file
/// \brief     Editor Gizmo interface
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================
#pragma once
#ifdef EDITOR

#include "lDefs.h"
#include "lMath.h"

/// draw list of ImGui, the gizmos draw with it
struct ImDrawList;

/// Lumen namespace
namespace Lumen
{
    CLASS_PTR_DEF(EditorGizmo);
    CLASS_PTR_DEF(EditorTools);
    CLASS_PTR_DEF(Entity);
    class CameraProjection;

    /// EditorGizmo class, handles over the Scene view to move, rotate or scale the selected entity: move arrows and plane squares, rotation rings, scale cubes
    class EditorGizmo
    {
        CLASS_NO_COPY_MOVE(EditorGizmo);

    public:
        /// destructor
        ~EditorGizmo();

        /// creates a smart pointer version of the editor gizmo
        static EditorGizmoPtr MakePtr();

        /// run editor gizmo in panel, highlight hovered handle, drag on left press to edit transform until release, Escape restores, hovered: mouse over view, may pick handles
        void Run(const CameraProjection &projection, const EntityPtr &entity, const EditorTools &tools, bool hovered);

        /// whether a handle is dragged
        [[nodiscard]] bool IsDragging() const;

        /// stop the drag, the transform stays as it is, and forget the handle under the mouse
        void Stop();

        /// length of the cone of an arrow of the move gizmo, a part of the length of the arrow
        static constexpr float cArrowHeadLength = 0.2f;

        /// radius of the cone of an arrow of the move gizmo, a part of the length of the arrow
        static constexpr float cArrowHeadRadius = 0.07f;

        /// draw move-gizmo-style arrow from a world-space start to its tip: a shaft and solid cone shaded by camera angle, cone length and radius are fractions of arrow length
        static void DrawArrow(ImDrawList *drawList, const CameraProjection &projection, const Math::Vector3 &start, const Math::Vector3 &tip,
            const Math::Vector4 &color, float alpha, float thickness, float headLength = cArrowHeadLength, float headRadius = cArrowHeadRadius);

        /// color of an axis of the gizmos, x red, y green and z blue
        [[nodiscard]] static const Math::Vector4 &AxisColor(int axis);

        /// color of a handle under the mouse or dragged, yellow
        [[nodiscard]] static const Math::Vector4 &ActiveColor();

        /// thickness of the lines of the gizmos, in pixels, from the size of the font
        [[nodiscard]] static float LineThickness();

    protected:
        /// constructs editor gizmo
        explicit EditorGizmo();

    private:
        /// private implementation
        CLASS_PIMPL_DEF(Impl);
    };
}
#endif
