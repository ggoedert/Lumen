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

    /// EditorScene class, panel showing the scene while it is edited, from its own editor camera moved with mouse and keyboard; there may be several, each with its own camera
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

        /// set whether the gizmo moves along the world axes (global) or along the axes of the selected entity (local)
        void SetGlobalTransform(bool global);

    protected:
        /// constructs editor scene
        explicit EditorScene(const EditorSelectionPtr &selection, int index);

    private:
        /// private implementation
        CLASS_PIMPL_DEF(Impl);
    };
}
#endif
