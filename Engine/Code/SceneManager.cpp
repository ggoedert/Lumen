//==============================================================================================================================================================================
/// \file
/// \brief     scene manager
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================

#include "lSceneManager.h"
#include "lCamera.h"
#include "lGeometry.h"
#include "lRenderer.h"

using namespace Lumen;

/// Lumen Hidden namespace
namespace Lumen::Hidden
{
    struct SceneManagerState
    {
        CLASS_NO_COPY_MOVE(SceneManagerState);

        /// default constructor
        explicit SceneManagerState() = default;

        /// current loaded scene
        ScenePtr mCurrentScene;

        /// map of component makers
        std::unordered_map<HashType, SceneManager::ComponentMaker, HashTypeHasher, HashTypeEqual> mComponentMakers;

        /// entities in the scene, an entity unregistered during a loop over them leaves an empty slot until the loop ends
        std::vector<EntityPtr> mEntities;

        /// count of the loops over the entities that are in progress
        int mEntityLoops = 0;

        /// whether the entities have empty slots to remove
        bool mEntitySlotsEmptied = false;

        /// map of components
        std::unordered_map<HashType, std::vector<ComponentPtr>, HashTypeHasher, HashTypeEqual> mComponentsMap;

#ifdef EDITOR
        /// scene state
        Serialized::Type mSceneState;
#endif
    };

    static std::unique_ptr<SceneManagerState> gSceneManagerState;

    /// a loop over the entities in progress, the last one to end removes the slots emptied meanwhile
    struct EntityLoop
    {
        CLASS_NO_COPY_MOVE(EntityLoop);

        /// begins the loop
        explicit EntityLoop(SceneManagerState &state) : mState(state) { mState.mEntityLoops++; }

        /// ends the loop
        ~EntityLoop()
        {
            if ((--mState.mEntityLoops == 0) && mState.mEntitySlotsEmptied)
            {
                RemoveFromVector(mState.mEntities, nullptr);
                mState.mEntitySlotsEmptied = false;
            }
        }

        /// scene manager state
        SceneManagerState &mState;
    };

    /// call a function with each entity, the function may register and unregister entities, and unload the scene
    template<typename Function>
    static void ForEachEntity(Function function)
    {
        SceneManagerState &state = *gSceneManagerState;
        EntityLoop loop(state);

        // the loop goes by index, the vector only grows while it runs, an entity registered by the function is called from the next loop on
        const size_t count = state.mEntities.size();
        for (size_t i = 0; i < count; i++)
        {
            // the copy keeps the entity alive until its call returns, an unregistered entity left its slot empty
            if (EntityPtr entity = state.mEntities[i])
            {
                function(*entity);
            }
        }
    }
}

/// initialize scene manager namespace
void SceneManager::Initialize()
{
    if (!Hidden::gSceneManagerState)
    {
        Hidden::gSceneManagerState = std::make_unique<Hidden::SceneManagerState>();
    }
}

/// shutdown scene manager namespace
void SceneManager::Shutdown()
{
    L_ASSERT(Hidden::gSceneManagerState);
    Unload();
    Hidden::gSceneManagerState.reset();
}

/// register component maker
void SceneManager::RegisterComponentMaker(HashType type, const ComponentMaker &maker)
{
    SceneManager::Initialize();
    L_ASSERT(!Hidden::gSceneManagerState->mComponentMakers.contains(type));
    Hidden::gSceneManagerState->mComponentMakers[type] = maker;
}

/// load scene
bool SceneManager::Load(ScenePtr scene)
{
    L_ASSERT(Hidden::gSceneManagerState);
    Unload();
    Hidden::gSceneManagerState->mCurrentScene = std::move(scene);
    return Hidden::gSceneManagerState->mCurrentScene != nullptr;
}

/// unload current scene
void SceneManager::Unload()
{
    L_ASSERT(Hidden::gSceneManagerState);
    if (Hidden::gSceneManagerState->mCurrentScene)
    {
        Hidden::gSceneManagerState->mCurrentScene->Release();
        if (Hidden::gSceneManagerState->mEntityLoops > 0)
        {
            // called from inside a loop over the entities, the slots are emptied and the loop removes them when it ends
            for (size_t i = 0; i < Hidden::gSceneManagerState->mEntities.size(); i++)
            {
                Hidden::gSceneManagerState->mEntities[i].reset();
            }
            Hidden::gSceneManagerState->mEntitySlotsEmptied = true;
        }
        else
        {
            Hidden::gSceneManagerState->mEntities.clear();
        }
        Hidden::gSceneManagerState->mComponentsMap.clear();
        Hidden::gSceneManagerState->mCurrentScene.reset();
    }
}

/// get the current scene
ScenePtr SceneManager::CurrentScene()
{
    L_ASSERT(Hidden::gSceneManagerState);
    return Hidden::gSceneManagerState->mCurrentScene;
}

/// create component of a specific type
ComponentWeakPtr SceneManager::CreateComponent(const EngineWeakPtr &engine, const EntityWeakPtr &entity, Hash type)
{
    L_ASSERT(Hidden::gSceneManagerState);

    auto it = Hidden::gSceneManagerState->mComponentMakers.find(type);
    if (it == Hidden::gSceneManagerState->mComponentMakers.end())
    {
        return {};
    }
    return RegisterComponent(it->second(engine, entity));
}

/// register entity in the current scene
EntityWeakPtr SceneManager::RegisterEntity(const EntityPtr &entity)
{
    L_ASSERT(Hidden::gSceneManagerState);

    Hidden::gSceneManagerState->mEntities.push_back(entity);
    return entity;
}

/// unregister entity from the current scene
/// the passed EntityWeakPtr must have been originally created from a shared EntityPtr stored in the SceneManager
bool SceneManager::UnregisterEntity(const EntityWeakPtr &entity)
{
    L_ASSERT(Hidden::gSceneManagerState);

    auto lockedEntity = entity.lock();
    if (!lockedEntity)
    {
        return false;
    }

    // inside a loop over the entities the slot is emptied, removing it would move the entities the loop has not reached yet
    std::vector<EntityPtr> &entities = Hidden::gSceneManagerState->mEntities;
    if (Hidden::gSceneManagerState->mEntityLoops > 0)
    {
        auto it = std::find(entities.begin(), entities.end(), lockedEntity);
        if (it == entities.end())
        {
            return false;
        }
        it->reset();
        Hidden::gSceneManagerState->mEntitySlotsEmptied = true;
        return true;
    }
    return RemoveFromVector(entities, lockedEntity);
}

/// register component
ComponentWeakPtr SceneManager::RegisterComponent(const ComponentPtr &component)
{
    L_ASSERT(Hidden::gSceneManagerState);
    L_ASSERT(component);

    Hidden::gSceneManagerState->mComponentsMap[component->Type()].push_back(component);
    return component;
}

/// unregister component
bool SceneManager::UnregisterComponent(const ComponentWeakPtr &component)
{
    L_ASSERT(Hidden::gSceneManagerState);

    auto lockedComponent = component.lock();
    if (!lockedComponent)
    {
        return false;
    }

    // an entity kept alive by a loop can outlive the unload of the scene, its components are no longer here then
    auto it = Hidden::gSceneManagerState->mComponentsMap.find(lockedComponent->Type());
    if (it == Hidden::gSceneManagerState->mComponentsMap.end())
    {
        return false;
    }

    return RemoveFromVector(it->second, lockedComponent);
}

/// get all components of type
Components SceneManager::GetComponents(Hash type)
{
    L_ASSERT(Hidden::gSceneManagerState);
    Components result;

    auto it = Hidden::gSceneManagerState->mComponentsMap.find(type);
    if (it == Hidden::gSceneManagerState->mComponentsMap.end())
    {
        return result;
    }

    const auto &components = it->second;
    result.reserve(components.size());
    std::transform(components.begin(), components.end(), std::back_inserter(result),
        [](const ComponentPtr &comp) { return comp; });

    return result;
}

/// called on state change
void SceneManager::OnState(Application::State newState)
{
    L_ASSERT(Hidden::gSceneManagerState);

    Hidden::ForEachEntity([newState](Entity &entity) { entity.OnState(newState); });
}

/// run application
void SceneManager::Run()
{
    L_ASSERT(Hidden::gSceneManagerState);

    Hidden::ForEachEntity([](Entity &entity) { entity.Run(); });
}

#ifdef EDITOR
/// capture current scene state
void SceneManager::CaptureSnapshot()
{
    Hidden::gSceneManagerState->mSceneState.clear();
    if (!Hidden::gSceneManagerState->mCurrentScene)
    {
        return;
    }

    // Serialize throws on data it can not write, the game then plays without a snapshot and stop keeps the scene as it is
    try
    {
        Hidden::gSceneManagerState->mCurrentScene->Serialize(Hidden::gSceneManagerState->mSceneState, true);
    }
    catch (const std::exception &e)
    {
        DebugLog::Error("Unable to capture the scene snapshot, {}", e.what());
        Hidden::gSceneManagerState->mSceneState.clear();
    }
}

/// restore scene state from the last captured snapshot
void SceneManager::RestoreSnapshot()
{
    if (Hidden::gSceneManagerState->mCurrentScene && !Hidden::gSceneManagerState->mSceneState.empty())
    {
        Hidden::gSceneManagerState->mCurrentScene->Release();

        // Deserialize throws on bad data or a missing asset and leaves the scene empty, the editor goes on with that empty scene
        try
        {
            Hidden::gSceneManagerState->mCurrentScene->Deserialize(Hidden::gSceneManagerState->mSceneState, true);
        }
        catch (const std::exception &e)
        {
            DebugLog::Error("Unable to restore the scene snapshot, the scene is now empty, {}", e.what());
        }
        Hidden::gSceneManagerState->mSceneState.clear();
    }
}
#endif
