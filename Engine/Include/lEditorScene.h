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

    /// EditorScene class, a panel to look at the scene while it is edited: it draws the scene from a camera of its own, an editor camera
    /// that is moved with the mouse and the keyboard, there may be several of these panels, each with its camera
    class EditorScene
    {
        CLASS_NO_DEFAULT_CTOR(EditorScene);
        CLASS_NO_COPY_MOVE(EditorScene);

    public:
        /// destructor
        ~EditorScene();

        /// creates a smart pointer version of the editor scene, the index tells the panels apart and gives each its name
        static EditorScenePtr MakePtr(const EditorSelectionPtr &selection, int index);

        /// editor scene dialog name, of this panel
        [[nodiscard]] const char *Name() const;

        /// run editor scene
        void Run(Lumen::EnginePtr engine);

        /// return editor scene window visibility
        bool Visible();

        /// set editor scene window visibility
        void Show(bool visible);

    protected:
        /// constructs editor scene
        explicit EditorScene(const EditorSelectionPtr &selection, int index);

    private:
        /// private implementation
        CLASS_PIMPL_DEF(Impl);
    };
}
#endif
