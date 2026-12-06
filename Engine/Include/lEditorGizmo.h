//==============================================================================================================================================================================
/// \file
/// \brief     Editor Gizmo interface
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================
#pragma once
#ifdef EDITOR

#include "lDefs.h"

/// Lumen namespace
namespace Lumen
{
    CLASS_PTR_DEF(EditorGizmo);
    CLASS_PTR_DEF(EditorTools);
    CLASS_PTR_DEF(Entity);
    class CameraProjection;

    /// EditorGizmo class, the handles a Scene panel draws on the selected entity to move, rotate or scale it with the mouse, drawn over the view of
    /// the panel: arrows and plane squares that move, rings that rotate, axes with cubes that scale; each panel has its own
    class EditorGizmo
    {
        CLASS_NO_COPY_MOVE(EditorGizmo);

    public:
        /// destructor
        ~EditorGizmo();

        /// creates a smart pointer version of the editor gizmo
        static EditorGizmoPtr MakePtr();

        /// run the gizmo of an entity in the view of the current panel with the tool of the editor: the handle under the mouse is highlighted, a left press
        /// on it starts a drag that changes the transform of the entity until the button is released, Escape puts it back; hovered tells the mouse is
        /// over the view and may pick a handle
        void Run(const CameraProjection &projection, const EntityPtr &entity, const EditorTools &tools, bool hovered);

        /// whether a handle is dragged
        [[nodiscard]] bool IsDragging() const;

        /// stop the drag, the transform stays as it is, and forget the handle under the mouse
        void Stop();

    protected:
        /// constructs editor gizmo
        explicit EditorGizmo();

    private:
        /// private implementation
        CLASS_PIMPL_DEF(Impl);
    };
}
#endif
