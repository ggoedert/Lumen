//==============================================================================================================================================================================
/// \file
/// \brief     Editor Scene interface
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================
#pragma once
#ifdef EDITOR

#include "lDefs.h"
#include "lSerializedData.h"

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
        /// how the panel looks at the scene: free in perspective, or orthographic along an axis of the world from its positive or its negative side, the
        /// direction locked; PositiveX and NegativeX show the YZ plane, PositiveY and NegativeY the XZ plane (top and bottom), PositiveZ and NegativeZ the XY plane
        enum class ViewMode
        {
            Perspective, ///< perspective, the camera turns freely
            PositiveX,   ///< orthographic from +X, looking along -X, Z to the right and Y up
            NegativeX,   ///< orthographic from -X, looking along +X, Z to the left and Y up
            PositiveY,   ///< orthographic from +Y, the top view, looking down, X to the right and Z up
            NegativeY,   ///< orthographic from -Y, the bottom view, looking up, X to the right and Z down
            PositiveZ,   ///< orthographic from +Z, looking along -Z, X to the left and Y up
            NegativeZ    ///< orthographic from -Z, looking along +Z, X to the right and Y up
        };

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

        /// how the panel looks at the scene
        [[nodiscard]] ViewMode GetViewMode() const;

        /// set how the panel looks at the scene, as the view gizmo does: the point at the center of the view stays there and keeps its size on the screen
        void SetViewMode(ViewMode mode);

        /// whether the panel looks at the scene orthographically, along an axis
        [[nodiscard]] bool IsOrthographic() const;

        /// read the view of the panel from the editor settings, its mode, the position and direction of its camera and its orthographic size; a missing or
        /// invalid view keeps the one the panel has
        void Load(const Serialized::Type &view);

        /// write the view of the panel to the editor settings, its mode by name, the position and direction of its camera and its orthographic size
        void Save(Serialized::Type &view) const;

    protected:
        /// constructs editor scene
        explicit EditorScene(const EditorSelectionPtr &selection, const EditorToolsPtr &tools, int index);

    private:
        /// private implementation
        CLASS_PIMPL_DEF(Impl);
    };
}
#endif
