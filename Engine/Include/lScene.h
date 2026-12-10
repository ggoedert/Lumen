//==============================================================================================================================================================================
/// \file
/// \brief     scene interface
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================
#pragma once

#include "lDefs.h"
#include "lExpected.h"
#include "lAsset.h"
#include "lApplication.h"

/// Lumen namespace
namespace Lumen
{
    CLASS_PTR_DEF(Scene);
    CLASS_WEAK_PTR_DEF(Scene);
    CLASS_PTR_DEF(Application);
    CLASS_PTR_DEF(Entity);
    CLASS_WEAK_PTR_DEF(Entity);
    CLASS_PTR_DEF(Component);
    CLASS_WEAK_PTR_DEF(Component);

    /// Physics namespace
    namespace Physics
    {
        /// the world of a scene
        class World;
    }

    /// alias for collection of components
    using Components = std::vector<ComponentWeakPtr>;

    /// alias for collection of entities
    using Entities = std::vector<EntityWeakPtr>;

    /// Scene class
    class Scene : public Asset
    {
        CLASS_NO_DEFAULT_CTOR(Scene);
        CLASS_NO_COPY_MOVE(Scene);
        OBJECT_TYPEINFO;

    public:
        /// destructor
        ~Scene() override;

        /// creates a smart pointer version of the scene
        static AssetPtr MakePtr(Application &application, const std::filesystem::path &path);

        /// register scene name / path
        static void Register(std::string_view name, std::string_view path);

        /// find scene path from name
        static Expected<std::string_view> Find(std::string_view name);

        /// scenes are cached in the Library
        [[nodiscard]] bool SupportsLibrary() const override;

        /// create an entity owned by this scene, the scene saves it and releases it with its other entities
        EntityWeakPtr CreateEntity(std::string_view name);

        /// destroy an entity of this scene, with its components and its children, an entity that is running stays alive until its run returns
        bool DestroyEntity(const EntityWeakPtr &entity);

        /// copy an entity and its children, with their components, under the same parent, copy is last among its siblings and has the same name, empty when it can not be made
        EntityWeakPtr DuplicateEntity(const EntityWeakPtr &entity);

        /// get the entities without a parent, in the order of the scene, the others are reached with Entity::GetChildren
        [[nodiscard]] Entities GetRootEntities() const;

        /// find the first entity of a name, the roots and their children depth first, in the order of the scene, empty when there is none
        [[nodiscard]] EntityWeakPtr FindEntity(std::string_view name) const;

        /// get the components of a type from all the entities
        [[nodiscard]] Components GetComponents(Hash type) const;

        /// called on state change, the scene manager calls it for the current scene
        void OnState(Application::State newState);

        /// run the entities, then draw them, the scene manager calls it for the current scene
        void Run();

        /// run fixed-step entities, the scene manager calls this for the current scene, behaviors run FixedUpdate, then its physics world steps bodies and delivers collisions
        void FixedRun();

        /// show moving bodies a fraction past the last fixed step; the scene manager calls it for the current scene after fixed steps, before its run
        void Interpolate(float fraction);

        /// the physics world of the scene, none before its first fixed step and after it is released
        [[nodiscard]] Physics::World *GetPhysicsWorld() const;

        /// serialize
        void Serialize(Serialized::Type &out, bool packed) const override;

        /// deserialize, on failure the scene is left empty
        void Deserialize(const Serialized::Type &in, bool packed) override;

        /// save scene
        bool Save() const override;

        /// load scene
        bool Load() override;

        /// release scene
        void Release() override;

    private:
        /// constructor
        explicit Scene(Lumen::Application &application, const std::filesystem::path &path);

        /// private implementation
        CLASS_PIMPL_DEF(Impl);
    };
}
