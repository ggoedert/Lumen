//==============================================================================================================================================================================
/// \file
/// \brief     Editor Hierarchy interface
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================
#pragma once
#ifdef EDITOR

#include "lDefs.h"

/// Lumen namespace
namespace Lumen
{
    CLASS_PTR_DEF(EditorHierarchy);
    CLASS_PTR_DEF(EditorSelection);

    /// EditorHierarchy class, the tree of the entities of the current scene
    class EditorHierarchy
    {
        CLASS_NO_DEFAULT_CTOR(EditorHierarchy);
        CLASS_NO_COPY_MOVE(EditorHierarchy);

    public:
        /// destructor
        ~EditorHierarchy();

        /// creates a smart pointer version of the editor hierarchy
        static EditorHierarchyPtr MakePtr(const EditorSelectionPtr &selection);

        /// editor hierarchy dialog name
        static const char *Name();

        /// run editor hierarchy
        void Run();

        /// return editor hierarchy window visibility
        bool Visible();

        /// set editor hierarchy window visibility
        void Show(bool visible);

    protected:
        /// constructs editor hierarchy
        explicit EditorHierarchy(const EditorSelectionPtr &selection);

    private:
        /// private implementation
        CLASS_PIMPL_DEF(Impl);
    };
}
#endif
