//==============================================================================================================================================================================
/// \file
/// \brief     Editor Inspector interface
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================
#pragma once
#ifdef EDITOR

#include "lDefs.h"

/// Lumen namespace
namespace Lumen
{
    CLASS_PTR_DEF(EditorInspector);
    CLASS_PTR_DEF(EditorSelection);

    /// EditorInspector class, the properties of the selected object, a change is sent back to the object that has the property
    class EditorInspector
    {
        CLASS_NO_DEFAULT_CTOR(EditorInspector);
        CLASS_NO_COPY_MOVE(EditorInspector);

    public:
        /// destructor
        ~EditorInspector();

        /// creates a smart pointer version of the editor inspector
        static EditorInspectorPtr MakePtr(const EditorSelectionPtr &selection);

        /// shutdown editor inspector, what was changed in the asset it edits is saved
        void Shutdown();

        /// editor inspector dialog name
        static const char *Name();

        /// run editor inspector
        void Run();

        /// whether the asset it edits was changed since it was saved
        [[nodiscard]] bool Dirty() const;

        /// save the asset it edits when it was changed, its source and its Library entry
        void Save();

        /// return editor inspector window visibility
        bool Visible();

        /// set editor inspector window visibility
        void Show(bool visible);

    protected:
        /// constructs editor inspector
        explicit EditorInspector(const EditorSelectionPtr &selection);

    private:
        /// private implementation
        CLASS_PIMPL_DEF(Impl);
    };
}
#endif
