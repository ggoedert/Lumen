//==============================================================================================================================================================================
/// \file
/// \brief     Behavior interface
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================
#pragma once

#include "lComponent.h"
#include "lProperty.h"

/// Lumen namespace
namespace Lumen
{
    CLASS_PTR_DEF(Behavior);
    CLASS_WEAK_PTR_DEF(Behavior);

    /// Behavior class
    class Behavior : public Component, public std::enable_shared_from_this<Behavior>
    {
        CLASS_NO_DEFAULT_CTOR(Behavior);
        CLASS_NO_COPY_MOVE(Behavior);

    public:
        /// constructor
        explicit Behavior(HashType type, std::string_view name, const EntityWeakPtr &entity);

        /// destructor
        ~Behavior() override;

        /// control enabled
        void Enable(bool enable);

        /// return enabled
        [[nodiscard]] bool Enabled();

        /// update is called once per frame
        virtual void Update() {}

        /// run component
        void Run() override;

        /// serialize the properties, a behavior with more to save overrides it and calls it first
        void Serialize(Serialized::Type &out, bool packed) const override;

        /// deserialize the properties, a behavior with more to load overrides it and calls it first
        void Deserialize(const Serialized::Type &in, bool packed) override;

#ifdef EDITOR
        /// get the properties the editor shows, the ones declared that are not hidden, a behavior with more to show overrides it and calls it first
        void GetEditorProperties(EditorProperties &properties) const override;

        /// apply a property that was changed in the editor to the declared property of its name, then call OnPropertyChanged
        bool SetEditorProperty(const EditorProperty &property) override;
#endif

        /// called after the editor changed a property, in the Inspector or with a reset, not after a load
        virtual void OnPropertyChanged(std::string_view name) {}

    private:
        friend class PropertyBase;

        /// add a property declared by the behavior, the editor shows them in that order
        void RegisterProperty(PropertyBase &property);

        /// private implementation
        CLASS_PIMPL_DEF(Impl);
    };
}
