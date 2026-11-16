//==============================================================================================================================================================================
/// \file
/// \brief     entity interface
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================
#pragma once

#include "lSerializedData.h"
#include "lObject.h"
#include "lApplication.h"
#include "lSceneManager.h"

/// Lumen namespace
namespace Lumen
{
    CLASS_WEAK_PTR_DEF(Engine);
    CLASS_PTR_DEF(Entity);
    CLASS_WEAK_PTR_DEF(Entity);
    CLASS_WEAK_PTR_DEF(Transform);
    CLASS_WEAK_PTR_DEF(Component);

    /// Entity class
    class Entity : public Object, public std::enable_shared_from_this<Entity>
    {
        CLASS_NO_COPY_MOVE(Entity);
        OBJECT_TYPEINFO;
        friend class Scene;

    public:
        /// destroys entity
        ~Entity() override;

        /// serialize
        void Serialize(Serialized::Type &out, bool packed) const;

        /// deserialize
        void Deserialize(const Serialized::Type &in, bool packed);

        /// get application
        [[nodiscard]] Application &GetApplication();

        /// get name
        [[nodiscard]] std::string_view Name() const;

        /// get transform
        [[nodiscard]] TransformWeakPtr Transform() const;

        /// get the parent entity, empty for a root
        [[nodiscard]] EntityWeakPtr GetParent() const;

        /// set the parent entity, an entity of the same scene, an empty parent makes it a root
        void SetParent(const EntityWeakPtr &parent);

        /// get the child entities
        [[nodiscard]] Entities GetChildren() const;

        /// get component
        [[nodiscard]] ComponentWeakPtr Component(Hash type) const;

        /// get all the components of a type
        [[nodiscard]] Components GetComponents(Hash type) const;

        /// add a component
        [[maybe_unused]] ComponentWeakPtr AddComponent(Hash type);

#ifdef EDITOR
        /// get the properties the editor shows
        void GetEditorProperties(EditorProperties &properties) const override;

        /// apply a property that was changed in the editor
        bool SetEditorProperty(const EditorProperty &property) override;
#endif

    protected:
        /// called on state change
        void OnState(Lumen::Application::State newState);

        /// run entity
        void Run();

    private:
        /// constructs a entity
        explicit Entity();

        /// custom smart pointer maker, entities are created with Scene::CreateEntity and owned by their scene
        static EntityPtr MakePtr(Lumen::Application &application, std::string_view name);

        /// private implementation
        CLASS_PIMPL_DEF(Impl);
    };
}
