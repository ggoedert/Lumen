//==============================================================================================================================================================================
/// \file
/// \brief     Editor Selection
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================
#ifdef EDITOR

#include "lEditorSelection.h"
#include "lEntity.h"

/// \cond
#include <map>
/// \endcond

using namespace Lumen;

/// EditorSelection::Impl class
class EditorSelection::Impl
{
    CLASS_NO_COPY_MOVE(Impl);
    CLASS_PTR_UNIQUEMAKER(Impl);

public:
    /// constructs editor selection
    explicit Impl() = default;

    /// destructor
    ~Impl() = default;

    /// get the selected entity
    [[nodiscard]] EntityWeakPtr GetEntity() const
    {
        return mEntity;
    }

    /// whether an entity is the selected one
    [[nodiscard]] bool IsSelected(const EntityWeakPtr &entity) const
    {
        EntityPtr entityLock = entity.lock();
        return entityLock && (entityLock == mEntity.lock());
    }

    /// select an entity, an empty one clears the selection
    void Select(const EntityWeakPtr &entity)
    {
        // a selection whose entity is gone still counts as one, clearing it is a change
        EntityPtr selected = entity.lock();
        if ((selected == mEntity.lock()) && (mSelected == (selected != nullptr)))
        {
            return;
        }
        mEntity = selected;
        mSelected = (selected != nullptr);

        // the loop goes over a copy, a callback may add and remove callbacks
        const std::map<Id::Type, Callback> callbacks = mCallbacks;
        for (const auto &[id, callback] : callbacks)
        {
            if (mCallbacks.contains(id))
            {
                callback(mEntity);
            }
        }
    }

    /// add a callback of selection changes
    [[nodiscard]] Id::Type AddCallback(const Callback &callback)
    {
        const Id::Type id = mCallbackIds.Next();
        mCallbacks.emplace(id, callback);
        return id;
    }

    /// remove a callback
    void RemoveCallback(Id::Type id)
    {
        mCallbacks.erase(id);
    }

private:
    /// selected entity
    EntityWeakPtr mEntity;

    /// whether an entity was selected, it stays set when that entity is destroyed
    bool mSelected = false;

    /// callbacks of selection changes
    std::map<Id::Type, Callback> mCallbacks;

    /// generator of callback ids
    Id::Generator mCallbackIds;
};

//==============================================================================================================================================================================

/// constructs editor selection
EditorSelection::EditorSelection() : mImpl(EditorSelection::Impl::MakeUniquePtr()) {}

/// destructor
EditorSelection::~EditorSelection() = default;

/// creates a smart pointer version of the editor selection
EditorSelectionPtr EditorSelection::MakePtr()
{
    return EditorSelectionPtr(new EditorSelection());
}

/// get the selected entity, empty when nothing is selected
EntityWeakPtr EditorSelection::GetEntity() const
{
    return mImpl->GetEntity();
}

/// whether an entity is the selected one
bool EditorSelection::IsSelected(const EntityWeakPtr &entity) const
{
    return mImpl->IsSelected(entity);
}

/// select an entity, an empty one clears the selection
void EditorSelection::Select(const EntityWeakPtr &entity)
{
    mImpl->Select(entity);
}

/// clear the selection
void EditorSelection::Clear()
{
    mImpl->Select({});
}

/// add a callback of selection changes, returns the id that removes it
Id::Type EditorSelection::AddCallback(const Callback &callback)
{
    return mImpl->AddCallback(callback);
}

/// remove a callback
void EditorSelection::RemoveCallback(Id::Type id)
{
    mImpl->RemoveCallback(id);
}
#endif
