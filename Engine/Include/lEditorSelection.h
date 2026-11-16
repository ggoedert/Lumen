//==============================================================================================================================================================================
/// \file
/// \brief     Editor Selection interface
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================
#pragma once
#ifdef EDITOR

#include "lDefs.h"
#include "lId.h"

/// \cond
#include <functional>
/// \endcond

/// Lumen namespace
namespace Lumen
{
    CLASS_PTR_DEF(EditorSelection);
    CLASS_WEAK_PTR_DEF(Entity);

    /// EditorSelection class, the object selected in the editor, the editor makes one and its panels share it
    class EditorSelection
    {
        CLASS_NO_COPY_MOVE(EditorSelection);

    public:
        /// callback of a selection change, with the selected entity, empty when nothing is selected
        using Callback = std::function<void(const EntityWeakPtr &entity)>;

        /// destructor
        ~EditorSelection();

        /// creates a smart pointer version of the editor selection
        static EditorSelectionPtr MakePtr();

        /// get the selected entity, empty when nothing is selected
        [[nodiscard]] EntityWeakPtr GetEntity() const;

        /// whether an entity is the selected one
        [[nodiscard]] bool IsSelected(const EntityWeakPtr &entity) const;

        /// select an entity, an empty one clears the selection, the callbacks are called when the selection changes
        void Select(const EntityWeakPtr &entity);

        /// clear the selection
        void Clear();

        /// add a callback of selection changes, returns the id that removes it
        [[nodiscard]] Id::Type AddCallback(const Callback &callback);

        /// remove a callback
        void RemoveCallback(Id::Type id);

    protected:
        /// constructs editor selection
        explicit EditorSelection();

    private:
        /// private implementation
        CLASS_PIMPL_DEF(Impl);
    };
}
#endif
