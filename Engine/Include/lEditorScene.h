//==============================================================================================================================================================================
/// \file
/// \brief     Editor Scene interface
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================
#pragma once
#ifdef EDITOR

#include "lDefs.h"

/// Lumen namespace
namespace Lumen
{
    CLASS_PTR_DEF(Engine);
    CLASS_PTR_DEF(EditorScene);
    CLASS_PTR_DEF(EditorSelection);

    /// EditorScene class
    class EditorScene
    {
        CLASS_NO_DEFAULT_CTOR(EditorScene);
        CLASS_NO_COPY_MOVE(EditorScene);

    public:
        /// destructor
        ~EditorScene();

        /// creates a smart pointer version of the editor scene
        static EditorScenePtr MakePtr(const EditorSelectionPtr &selection);

        /// editor scene dialog name
        static const char *Name();

        /// run editor scene
        void Run(Lumen::EnginePtr engine);

        /// return editor scene window visibility
        bool Visible();

        /// set editor scene window visibility
        void Show(bool visible);

    protected:
        /// constructs editor scene
        explicit EditorScene(const EditorSelectionPtr &selection);

    private:
        /// private implementation
        CLASS_PIMPL_DEF(Impl);
    };
}
#endif
