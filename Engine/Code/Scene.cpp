//==============================================================================================================================================================================
/// \file
/// \brief     Scene
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================

#include "lScene.h"
#include "lStringMap.h"
#include "lAssetManager.h"
#include "lEntity.h"
#include "lSceneManager.h"
#include "lAmbient.h"
#include "PhysicsWorld.h"

/// \cond
#include <algorithm>
#include <iterator>
/// \endcond

using namespace Lumen;

/// Lumen Hidden namespace
namespace Lumen::Hidden
{
    /// name token
    const std::string cNameToken = std::string("Name");

    /// name token packed
    const Hash cNameTokenPacked = Serialized::PackToken(cNameToken);

    /// children token, the entities nested in an entity
    const std::string cChildrenToken = std::string("Children");

    /// children token packed
    const Hash cChildrenTokenPacked = Serialized::PackToken(cChildrenToken);
}

/// Scene::Impl class
class Scene::Impl
{
    CLASS_NO_DEFAULT_CTOR(Impl);
    CLASS_NO_COPY_MOVE(Impl);
    CLASS_PTR_UNIQUEMAKER(Impl);

public:
    /// constructs a scene
    explicit Impl(Scene &owner, Lumen::Application &application) : mOwner(owner), mApplication(application) {}

    /// destructor
    ~Impl() = default;

    /// register scene name / path
    static void Register(std::string_view name, std::string_view path)
    {
        // register asset
        mAssetPaths.insert_or_assign(std::string(name), path);
    }

    /// find scene path from name
    static Expected<std::string_view> Find(std::string_view name)
    {
        // find asset
        auto it = mAssetPaths.find(name);
        if (it != mAssetPaths.end())
        {
            return it->second;
        }

        // none found
        return Expected<std::string_view>::Unexpected(std::format("Scene path for '{}' not found", name));
    }

    /// a loop over the entities in progress, the last one to end removes the slots emptied meanwhile
    struct EntityLoop
    {
        CLASS_NO_COPY_MOVE(EntityLoop);

        /// begins the loop
        explicit EntityLoop(Impl &scene) : mScene(scene) { mScene.mEntityLoops++; }

        /// ends the loop
        ~EntityLoop()
        {
            if ((--mScene.mEntityLoops == 0) && mScene.mEntitySlotsEmptied)
            {
                RemoveFromVector(mScene.mEntities, nullptr);
                mScene.mEntitySlotsEmptied = false;
            }
        }

        /// scene of the loop
        Impl &mScene;
    };

    /// call a function with each entity, the function may create and destroy entities, and release the scene
    template<typename Function>
    void ForEachEntity(Function function)
    {
        EntityLoop loop(*this);

        // the loop goes by index, the vector only grows while it runs, an entity created by the function is called from the next loop on
        const size_t count = mEntities.size();
        for (size_t i = 0; i < count; i++)
        {
            // the copy keeps the entity alive until its call returns, a destroyed entity left its slot empty
            if (EntityPtr entity = mEntities[i])
            {
                function(*entity);
            }
        }
    }

    /// create an entity owned by this scene
    EntityWeakPtr CreateEntity(std::string_view name)
    {
        return mEntities.emplace_back(Lumen::Entity::MakePtr(mApplication, name));
    }

    /// destroy an entity of this scene, with its components and its children
    bool DestroyEntity(const EntityWeakPtr &entity)
    {
        EntityPtr entityPtr = entity.lock();
        if (!entityPtr || (std::find(mEntities.begin(), mEntities.end(), entityPtr) == mEntities.end()))
        {
            return false;
        }

        // the children go with their parent, the components of each are told before it goes
        for (const EntityWeakPtr &child : entityPtr->GetChildren())
        {
            DestroyEntity(child);
        }
        entityPtr->OnRemove();

        // inside a loop over the entities the slot is emptied, removing it would move the entities the loop has not reached yet; a component
        // told above may have destroyed the entity already
        auto it = std::find(mEntities.begin(), mEntities.end(), entityPtr);
        if (it == mEntities.end())
        {
            return true;
        }
        if (mEntityLoops > 0)
        {
            it->reset();
            mEntitySlotsEmptied = true;
        }
        else
        {
            mEntities.erase(it);
        }
        return true;
    }

    /// get the entities without a parent
    Entities GetRootEntities() const
    {
        Entities result;
        for (const EntityPtr &entity : mEntities)
        {
            if (entity && entity->GetParent().expired())
            {
                result.push_back(entity);
            }
        }
        return result;
    }

    /// get the components of a type from all the entities
    Components GetComponents(Hash type) const
    {
        Components result;
        for (const EntityPtr &entity : mEntities)
        {
            if (entity)
            {
                Components components = entity->GetComponents(type);
                result.insert(result.end(), components.begin(), components.end());
            }
        }
        return result;
    }

    /// called on state change
    void OnState(Lumen::Application::State newState)
    {
        ForEachEntity([newState](Lumen::Entity &entity) { entity.OnState(newState); });

        // a stopped game has no bodies, the next play makes them where the entities are
        if ((newState == Lumen::Application::State::Stopped) && mPhysicsWorld)
        {
            mPhysicsWorld->Release();
            mPhysicsWorld.reset();
        }
    }

    /// run the entities, then draw them, so an entity moved by another one is drawn where it is now
    void Run()
    {
        // the ambient volumes add themselves as they run, and the renderers sample them as they draw
        Ambient::BeginFrame();
        ForEachEntity([](Lumen::Entity &entity) { entity.Run(); });
        ForEachEntity([](Lumen::Entity &entity) { entity.Render(); });
    }

    /// run the entities at the fixed step
    void FixedRun()
    {
        // the entities shown between two steps are put back at their bodies, the behaviors and the step see where they are
        if (mPhysicsWorld)
        {
            mPhysicsWorld->Restore();
        }
        ForEachEntity([](Lumen::Entity &entity) { entity.FixedRun(); });

        // the scene is released by a behavior, or has nothing to simulate
        if (!mPhysicsWorld && mEntities.empty())
        {
            return;
        }
        if (!mPhysicsWorld)
        {
            mPhysicsWorld = std::make_shared<Physics::World>();
        }

        // the copy keeps the world alive when a behavior releases the scene from a collision
        const std::shared_ptr<Physics::World> world = mPhysicsWorld;
        std::vector<EntityPtr> entities;
        std::copy_if(mEntities.begin(), mEntities.end(), std::back_inserter(entities), [](const EntityPtr &entity) { return entity != nullptr; });
        const float deltaTime = mApplication.FixedDeltaTime();
        world->Sync(entities, deltaTime);
        world->Step(deltaTime);
    }

    /// find an entity by name, the roots and their children depth first, in the order of the scene
    EntityWeakPtr FindEntity(std::string_view name) const
    {
        for (const EntityWeakPtr &root : GetRootEntities())
        {
            if (EntityWeakPtr found = FindEntity(root, name); !found.expired())
            {
                return found;
            }
        }
        return {};
    }

    /// find an entity by name, the entity and its children depth first
    static EntityWeakPtr FindEntity(const EntityWeakPtr &entity, std::string_view name)
    {
        EntityPtr entityPtr = entity.lock();
        if (!entityPtr)
        {
            return {};
        }
        if (entityPtr->Name() == name)
        {
            return entity;
        }
        for (const EntityWeakPtr &child : entityPtr->GetChildren())
        {
            if (EntityWeakPtr found = FindEntity(child, name); !found.expired())
            {
                return found;
            }
        }
        return {};
    }

    /// serialize an entity, with its children nested in it
    static void SerializeEntity(const Lumen::Entity &entity, Serialized::Type &out, bool packed)
    {
        Serialized::SerializeValue(out, packed, Hidden::cNameToken, Hidden::cNameTokenPacked, std::string(entity.Name()));
        entity.Serialize(out, packed);

        Serialized::Type children = Serialized::Type::array();
        for (const EntityWeakPtr &child : entity.GetChildren())
        {
            if (EntityPtr childPtr = child.lock())
            {
                Serialized::Type childData;
                SerializeEntity(*childPtr, childData, packed);
                children.push_back(childData);
            }
        }
        if (!children.empty())
        {
            Serialized::SerializeValue(out, packed, Hidden::cChildrenToken, Hidden::cChildrenTokenPacked, children);
        }
    }

    /// serialize
    void Serialize(Serialized::Type &out, bool packed) const
    {
        // the root entities are an array, with the name inside each one, so that entities with the same name are all kept,
        // each entity holds its children the same way
        out = Serialized::Type::array();
        for (const EntityPtr &entity : mEntities)
        {
            if (entity && entity->GetParent().expired())
            {
                Serialized::Type entityData;
                SerializeEntity(*entity, entityData, packed);
                out.push_back(entityData);
            }
        }
    }

    /// deserialize an entity and the children nested in it, returns the entity
    EntityPtr DeserializeEntity(const Serialized::Type &entityData, bool packed, const EntityWeakPtr &parent)
    {
        Serialized::Type name;
        if (!Serialized::DeserializeValue(entityData, packed, Hidden::cNameToken, Hidden::cNameTokenPacked, name) || !name.is_string())
        {
            throw std::runtime_error("Unable to deserialize scene, an entity has no name");
        }
        EntityPtr entity = CreateEntity(name.get<std::string>()).lock();
        entity->Deserialize(entityData, packed);
        entity->SetParent(parent);

        Serialized::Type children;
        if (Serialized::DeserializeValue(entityData, packed, Hidden::cChildrenToken, Hidden::cChildrenTokenPacked, children))
        {
            if (!children.is_array())
            {
                throw std::runtime_error(std::format("Unable to deserialize scene, the children of entity {} must be an array", entity->Name()));
            }
            for (const Serialized::Type &childData : children)
            {
                DeserializeEntity(childData, packed, entity);
            }
        }
        return entity;
    }

    /// copy an entity and its children, with their components, under the same parent, through their serialized form: the copy is what loading the
    /// entity from a scene file would make
    EntityWeakPtr DuplicateEntity(const EntityWeakPtr &entity)
    {
        EntityPtr entityPtr = entity.lock();
        if (!entityPtr)
        {
            return {};
        }
        Serialized::Type entityData;
        SerializeEntity(*entityPtr, entityData, false);
        try
        {
            return DeserializeEntity(entityData, false, entityPtr->GetParent());
        }
        catch (const std::exception &e)
        {
            Lumen::DebugLog::Error("Unable to duplicate entity {}, {}", entityPtr->Name(), e.what());
            return {};
        }
    }

    /// deserialize
    void Deserialize(const Serialized::Type &in, bool packed)
    {
        if (!in.is_array())
        {
            throw std::runtime_error("Unable to deserialize scene, the entities must be an array");
        }

        // all or nothing: a failure part way (damaged Library entry, missing asset) must not leave a half built scene behind,
        // the caller falls back to the source and needs an empty scene to do so
        try
        {
            for (const Serialized::Type &entityData : in)
            {
                DeserializeEntity(entityData, packed, {});
            }
        }
        catch (...)
        {
            Release();
            throw;
        }
    }

    /// save scene
    bool Save() const
    {
        const std::filesystem::path &path = mOwner.Path();
        Lumen::DebugLog::Info("Scene::Save {}", path.generic_string());

        // serialize and write the scene to Assets, the source of truth
        Serialized::Type assetsData;
        Serialize(assetsData, FileSystem::IsPacked(path));
        if (!FileSystem::WriteSerializedData(path, assetsData))
        {
            return false;
        }

        // refresh the Library cache, best effort: the scene is saved either way, a failed cache write only means the next load reads the source
        if (!AssetManager::UpdateLibrary(mOwner))
        {
            DebugLog::Warning("Unable to update the Library entry of {}", path.generic_string());
        }
        return true;
    }

    /// load scene from its source, a scene file in our own format
    bool Load()
    {
        const std::filesystem::path &path = mOwner.Path();
        Lumen::DebugLog::Info("Scene::Load {}", path.generic_string());

        // loading twice must not duplicate the entities
        Release();
        return AssetManager::DeserializeSource(mOwner);
    }

    /// release scene
    void Release()
    {
        // the bodies go first, the world is made again at the next fixed step
        if (mPhysicsWorld)
        {
            mPhysicsWorld->Release();
            mPhysicsWorld.reset();
        }

        if (!mEntities.empty())
        {
            Lumen::DebugLog::Info("Scene::Release");

            // the components are told first, while every entity is still there
            const std::vector<EntityPtr> entities = mEntities;
            for (const EntityPtr &entity : entities)
            {
                if (entity)
                {
                    entity->OnRemove();
                }
            }

            // the entities are destroyed once the list is empty, inside a loop over them the slots are emptied and the loop removes them
            std::vector<EntityPtr> released;
            if (mEntityLoops > 0)
            {
                released = mEntities;
                std::fill(mEntities.begin(), mEntities.end(), nullptr);
                mEntitySlotsEmptied = true;
            }
            else
            {
                released.swap(mEntities);
            }
        }
    }

    /// owner
    Scene &mOwner;

    /// application reference
    Lumen::Application &mApplication;

    /// entities of the scene, the scene owns them, an entity destroyed during a loop over them leaves an empty slot until the loop ends
    std::vector<EntityPtr> mEntities;

    /// count of the loops over the entities that are in progress
    int mEntityLoops = 0;

    /// whether the entities have empty slots to remove
    bool mEntitySlotsEmptied = false;

    /// the physics world, made at the first fixed step, shared with a step in progress
    std::shared_ptr<Physics::World> mPhysicsWorld;

    /// static map of asset names to paths
    static StringMap<std::string> mAssetPaths;
};

StringMap<std::string> Scene::Impl::mAssetPaths;

//==============================================================================================================================================================================

/// constructor
Scene::Scene(Lumen::Application &application, const std::filesystem::path &path) : Asset(Type(), path), mImpl(Scene::Impl::MakeUniquePtr(*this, application)) {}

/// destroys scene
Scene::~Scene()
{
    Release();
}

/// creates a smart pointer version of the scene
AssetPtr Scene::MakePtr(Lumen::Application &application, const std::filesystem::path &path)
{
    return AssetPtr(new Scene(application, path));
}

/// register scene name / path
void Scene::Register(std::string_view name, std::string_view path)
{
    Scene::Impl::Register(name, path);
}

/// find scene path from name
Expected<std::string_view> Scene::Find(std::string_view name)
{
    return Scene::Impl::Find(name);
}

/// scenes are cached in the Library
bool Scene::SupportsLibrary() const
{
    return true;
}

/// create an entity owned by this scene
EntityWeakPtr Scene::CreateEntity(std::string_view name)
{
    return mImpl->CreateEntity(name);
}

/// destroy an entity of this scene, with its components and its children
bool Scene::DestroyEntity(const EntityWeakPtr &entity)
{
    return mImpl->DestroyEntity(entity);
}

/// get the entities without a parent
Entities Scene::GetRootEntities() const
{
    return mImpl->GetRootEntities();
}

/// get the components of a type from all the entities
Components Scene::GetComponents(Hash type) const
{
    return mImpl->GetComponents(type);
}

/// called on state change
void Scene::OnState(Lumen::Application::State newState)
{
    mImpl->OnState(newState);
}

/// run the entities
void Scene::Run()
{
    mImpl->Run();
}

/// run the entities at the fixed step
void Scene::FixedRun()
{
    mImpl->FixedRun();
}

/// show the moving bodies a fraction of a step past the last fixed step
void Scene::Interpolate(float fraction)
{
    if (mImpl->mPhysicsWorld)
    {
        mImpl->mPhysicsWorld->Interpolate(fraction);
    }
}

/// the physics world of the scene
Physics::World *Scene::GetPhysicsWorld() const
{
    return mImpl->mPhysicsWorld.get();
}

/// copy an entity and its children
EntityWeakPtr Scene::DuplicateEntity(const EntityWeakPtr &entity)
{
    return mImpl->DuplicateEntity(entity);
}

/// find an entity by name
EntityWeakPtr Scene::FindEntity(std::string_view name) const
{
    return mImpl->FindEntity(name);
}

/// serialize
void Scene::Serialize(Serialized::Type &out, bool packed) const
{
    mImpl->Serialize(out, packed);
}

/// deserialize
void Scene::Deserialize(const Serialized::Type &in, bool packed)
{
    mImpl->Deserialize(in, packed);
}

/// save scene
bool Scene::Save() const
{
    return mImpl->Save();
}

/// load scene
bool Scene::Load()
{
    return mImpl->Load();
}

/// release scene
void Scene::Release() 
{
    mImpl->Release();
}
