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
    CLASS_PTR_DEF(EditorTools);

    /// EditorScene class, panel showing the scene while it is edited, from its own editor camera moved with mouse and keyboard; there may be several, each with its own camera
    class EditorScene
    {
        CLASS_NO_DEFAULT_CTOR(EditorScene);
        CLASS_NO_COPY_MOVE(EditorScene);

    public:
        /// destructor
        ~EditorScene();

        /// creates a smart pointer version of the editor scene, the index tells the panels apart and gives each its name, the tools are shared by the panels
        static EditorScenePtr MakePtr(const EditorSelectionPtr &selection, const EditorToolsPtr &tools, int index);

        /// editor scene dialog name, of this panel
        [[nodiscard]] const char *Name() const;

        /// run editor scene
        void Run(Lumen::EnginePtr engine);

        /// return editor scene window visibility
        bool Visible();

        /// set editor scene window visibility
        void Show(bool visible);

        /// whether the mouse flies or pans the camera of the panel, or drags its gizmo, the keys of the tools are not taken then
        [[nodiscard]] bool IsMouseActive() const;

    protected:
        /// constructs editor scene
        explicit EditorScene(const EditorSelectionPtr &selection, const EditorToolsPtr &tools, int index);

    private:
        /// private implementation
        CLASS_PIMPL_DEF(Impl);
    };
}
#endif
