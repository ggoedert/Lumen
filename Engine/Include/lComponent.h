//==============================================================================================================================================================================
/// \file
/// \brief     Component interface
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================
#pragma once

#include "lEntity.h"
#include "lSceneManager.h"
#include "lProperty.h"

/// Lumen namespace
namespace Lumen
{
    CLASS_PTR_DEF(Component);
    CLASS_WEAK_PTR_DEF(Component);

    /// Component class, a part of an entity; the values it declares as Property members are saved and shown in the editor without code of its own
    class Component : public Object
    {
        CLASS_NO_DEFAULT_CTOR(Component);
        CLASS_NO_COPY_MOVE(Component);
        friend class Entity;
        friend class PropertyBase;

    public:
        /// serialize the declared properties, a component with more to save overrides it and calls it first
        virtual void Serialize(Serialized::Type &out, bool packed) const;

        /// deserialize the declared properties, a component with more to load overrides it and calls it first
        virtual void Deserialize(const Serialized::Type &in, bool packed);

#ifdef EDITOR
        /// get the properties the editor shows, the declared ones that are not hidden, a component with more to show overrides it and calls it first
        void GetEditorProperties(EditorProperties &properties) const override;

        /// apply a property that was changed in the editor to the declared property of its name, then call OnPropertyChanged
        bool SetEditorProperty(const EditorProperty &property) override;
#endif

        /// called after the editor changed a declared property, in the Inspector or with a reset, not after a load
        virtual void OnPropertyChanged(std::string_view name) {}

        /// get name
        [[nodiscard]] std::string_view Name() const;

        /// get owning entity
        [[nodiscard]] EntityWeakPtr Entity() const;

    protected:
        /// constructs a component with type, name, and parent. called by derived classes
        explicit Component(HashType type, std::string_view name, const EntityWeakPtr &entity);

        /// destroys component
        ~Component() override;

        /// called on state change: Running when the game plays, Paused, Stopping and Stopped in the editor
        virtual void OnState(Application::State newState) {}

    private:
        /// run component, once per frame
        virtual void Run() {}

        /// run component at the fixed step, zero or more times per frame before Run, only while the game plays
        virtual void FixedRun() {}

        /// called once when the component leaves its entity: removed from it, or the entity destroyed or released with its scene
        virtual void OnRemove() {}

        /// add a declared property, the editor shows them in that order
        void RegisterProperty(PropertyBase &property);

        /// private implementation
        CLASS_PIMPL_DEF(Impl);
    };
}
