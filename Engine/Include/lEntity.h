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

        /// set the name, false for an empty name, an entity is not left without one
        bool SetName(std::string_view name);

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

        /// get all the components, in their order on the entity
        [[nodiscard]] Components GetAllComponents() const;

        /// add a component
        [[maybe_unused]] ComponentWeakPtr AddComponent(Hash type);

        /// remove component, it is told first (Behavior::OnDestroy), false when not found, if removed while the entity runs stays alive until its run returns
        bool RemoveComponent(const ComponentWeakPtr &component);

        /// remove the first component of a type, false when there is none
        bool RemoveComponent(Hash type);

        /// get the first component of a class: entity->GetComponent<Lumen::Camera>().lock()
        template<typename T>
        [[nodiscard]] std::weak_ptr<T> GetComponent() const
        {
            return std::static_pointer_cast<T>(Component(T::Type()).lock());
        }

        /// get all the components of a class
        template<typename T>
        [[nodiscard]] std::vector<std::weak_ptr<T>> GetComponents() const
        {
            std::vector<std::weak_ptr<T>> result;
            for (const ComponentWeakPtr &component : GetComponents(T::Type()))
            {
                result.push_back(std::static_pointer_cast<T>(component.lock()));
            }
            return result;
        }

        /// add a component of a class
        template<typename T>
        [[maybe_unused]] std::weak_ptr<T> AddComponent()
        {
            return std::static_pointer_cast<T>(AddComponent(T::Type()).lock());
        }

        /// remove the first component of a class, false when there is none
        template<typename T>
        bool RemoveComponent()
        {
            return RemoveComponent(T::Type());
        }

#ifdef EDITOR
        /// get the properties the editor shows
        void GetEditorProperties(EditorProperties &properties) const override;

        /// apply a property that was changed in the editor
        bool SetEditorProperty(const EditorProperty &property) override;
#endif

    protected:
        /// called on state change
        void OnState(Lumen::Application::State newState);

        /// run entity, its components
        void Run();

        /// run entity at the fixed step, its components
        void FixedRun();

        /// draw entity, with its renderer, after every entity of the scene ran
        void Render();

        /// the entity leaves its scene, destroyed or released with it, each component is told
        void OnRemove();

    private:
        /// constructs a entity
        explicit Entity();

        /// custom smart pointer maker, entities are created with Scene::CreateEntity and owned by their scene
        static EntityPtr MakePtr(Lumen::Application &application, std::string_view name);

        /// private implementation
        CLASS_PIMPL_DEF(Impl);
    };
}
