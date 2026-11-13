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

using namespace Lumen;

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

    /// create an entity owned by this scene
    EntityWeakPtr CreateEntity(std::string_view name)
    {
        // entities unregistered at run time leave expired pointers behind, they are dropped each time the list doubles
        if (mEntities.size() >= mEntitiesPruneSize)
        {
            std::erase_if(mEntities, [](const EntityWeakPtr &entity) { return entity.expired(); });
            mEntitiesPruneSize = std::max<size_t>(cEntitiesPruneSize, mEntities.size() * 2);
        }
        return mEntities.emplace_back(Lumen::Entity::MakePtr(mApplication, name));
    }

    /// serialize
    void Serialize(Serialized::Type &out, bool packed) const
    {
        // the entities are an array, with the name inside each one, so that entities with the same name are all kept
        out = Serialized::Type::array();
        for (auto &entity : mEntities)
        {
            if (auto entityLock = entity.lock())
            {
                Serialized::Type entityData;
                Serialized::SerializeValue(entityData, packed, Serialized::cNameToken, Serialized::cNameTokenPacked, std::string(entityLock->Name()));
                entityLock->Serialize(entityData, packed);
                out.push_back(entityData);
            }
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
                Serialized::Type name;
                if (!Serialized::DeserializeValue(entityData, packed, Serialized::cNameToken, Serialized::cNameTokenPacked, name) || !name.is_string())
                {
                    throw std::runtime_error("Unable to deserialize scene, an entity has no name");
                }
                if (auto entityLock = CreateEntity(name.get<std::string>()).lock())
                {
                    entityLock->Deserialize(entityData, packed);
                }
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

    /// load scene
    bool Load()
    {
        const std::filesystem::path &path = mOwner.Path();
        Lumen::DebugLog::Info("Scene::Load {}", path.generic_string());

        // loading twice must not duplicate the entities
        Release();

        // Library first, then the source (which refreshes the Library)
        return AssetManager::LoadSerialized(mOwner);
    }

    /// release scene
    void Release()
    {
        if (!mEntities.empty())
        {
            Lumen::DebugLog::Info("Scene::Release");
            for (auto entityWeakPtr : mEntities)
            {
                SceneManager::UnregisterEntity(entityWeakPtr);
            }
            mEntities.clear();
            mEntitiesPruneSize = cEntitiesPruneSize;
        }
    }

    /// smallest size of the entities at which the expired ones are dropped
    static constexpr size_t cEntitiesPruneSize = 64;

    /// owner
    Scene &mOwner;

    /// application reference
    Lumen::Application &mApplication;

    /// entities in the scene
    Entities mEntities;

    /// size of the entities at which the expired ones are dropped next
    size_t mEntitiesPruneSize = cEntitiesPruneSize;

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
ScenePtr Scene::MakePtr(Lumen::Application &application, const std::filesystem::path &path)
{
    return ScenePtr(new Scene(application, path));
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
