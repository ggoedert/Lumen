//==============================================================================================================================================================================
/// \file
/// \brief     Editor Grid and Snapping interface
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================
#pragma once
#ifdef EDITOR

#include "lDefs.h"

/// Lumen namespace
namespace Lumen
{
    CLASS_PTR_DEF(EditorGridSnap);
    CLASS_PTR_DEF(EditorTools);

    /// EditorGridSnap class, the Grid and Snapping dialog, it sets whether the gizmo snaps and its move, rotate and scale steps
    class EditorGridSnap
    {
        CLASS_NO_DEFAULT_CTOR(EditorGridSnap);
        CLASS_NO_COPY_MOVE(EditorGridSnap);

    public:
        /// destructor
        ~EditorGridSnap();

        /// creates a smart pointer version of the editor grid and snapping dialog, it edits the tools of the editor
        static EditorGridSnapPtr MakePtr(const EditorToolsPtr &tools);

        /// editor grid and snapping dialog name
        static const char *Name();

        /// run editor grid and snapping dialog
        void Run();

        /// return editor grid and snapping window visibility
        bool Visible();

        /// set editor grid and snapping window visibility
        void Show(bool visible);

    protected:
        /// constructs editor grid and snapping dialog
        explicit EditorGridSnap(const EditorToolsPtr &tools);

    private:
        /// private implementation
        CLASS_PIMPL_DEF(Impl);
    };
}
#endif
