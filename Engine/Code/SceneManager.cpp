//==============================================================================================================================================================================
/// \file
/// \brief     scene manager
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================

#include "lSceneManager.h"
#include "lCamera.h"
#include "lCollider.h"
#include "lGeometry.h"
#include "lLight.h"
#include "lRenderer.h"
#include "lRigidbody.h"
#include "lAmbientVolume.h"

/// \cond
#include <algorithm>
/// \endcond

using namespace Lumen;

/// Lumen Hidden namespace
namespace Lumen::Hidden
{
    /// maker of a component type, with the name of the type
    struct ComponentMakerEntry
    {
        SceneManager::ComponentMaker mMaker;
        std::string mName;
    };

    /// makers of the component types, they register during static initialization and stay for the whole process: they are not part of the state
    /// that Initialize creates and Shutdown destroys, so the scene manager can be initialized again
    static std::unordered_map<HashType, ComponentMakerEntry, HashTypeHasher, HashTypeEqual> &GetComponentMakers()
    {
        static std::unordered_map<HashType, ComponentMakerEntry, HashTypeHasher, HashTypeEqual> makers;
        return makers;
    }

    /// state of a run of the scene manager, from Initialize to Shutdown
    struct SceneManagerState
    {
        CLASS_NO_COPY_MOVE(SceneManagerState);

        /// default constructor
        explicit SceneManagerState() = default;

        /// current loaded scene
        ScenePtr mCurrentScene;

#ifdef EDITOR
        /// scene state
        Serialized::Type mSceneState;
#endif
    };

    static std::unique_ptr<SceneManagerState> gSceneManagerState;

}

/// initialize scene manager namespace
void SceneManager::Initialize()
{
    if (!Hidden::gSceneManagerState)
    {
        Hidden::gSceneManagerState = std::make_unique<Hidden::SceneManagerState>();
    }

    // the engine components register their makers from static initializers, that run only when their object files are linked, and a static
    // library links an object file only when it is referenced: checking their makers by name references them
    const auto &makers = Hidden::GetComponentMakers();
    const std::pair<HashType, std::string_view> engineComponents[] = {
        { Camera::Type(), Camera::Name() }, { Geometry::Type(), Geometry::Name() }, { Light::Type(), Light::Name() }, { Renderer::Type(), Renderer::Name() },
        { Rigidbody::Type(), Rigidbody::Name() }, { BoxCollider::Type(), BoxCollider::Name() }, { SphereCollider::Type(), SphereCollider::Name() },
        { CapsuleCollider::Type(), CapsuleCollider::Name() }, { AmbientVolume::Type(), AmbientVolume::Name() } };
    for (const auto &[type, name] : engineComponents)
    {
        L_CHECK_MSG(makers.contains(type), "Component type '{}' has no maker", name);
    }
}

/// shutdown scene manager namespace
void SceneManager::Shutdown()
{
    L_ASSERT(Hidden::gSceneManagerState);
    Unload();
    Hidden::gSceneManagerState.reset();
}

/// register the maker of a component type, with the name of the type
void SceneManager::RegisterComponentMaker(HashType type, std::string_view name, const ComponentMaker &maker)
{
    // checked in every build: a second maker with the same type hash would replace the first, and its components would be made for both types
    auto &makers = Hidden::GetComponentMakers();
    auto makerIt = makers.find(type);
    L_CHECK_MSG(makerIt == makers.end(), "Component types '{}' and '{}' have the same type hash", makerIt->second.mName, name);
    makers.emplace(type, Hidden::ComponentMakerEntry { maker, std::string(name) });
}

/// load scene
bool SceneManager::Load(ScenePtr scene)
{
    L_ASSERT(Hidden::gSceneManagerState);

    // a scene owns its entities, only the scene that was current is released
    if (scene != Hidden::gSceneManagerState->mCurrentScene)
    {
        Unload();
        Hidden::gSceneManagerState->mCurrentScene = std::move(scene);
    }
    return Hidden::gSceneManagerState->mCurrentScene != nullptr;
}

/// unload current scene
void SceneManager::Unload()
{
    L_ASSERT(Hidden::gSceneManagerState);

    // the scene destroys its own entities and their components, another loaded scene keeps its own
    if (Hidden::gSceneManagerState->mCurrentScene)
    {
        Hidden::gSceneManagerState->mCurrentScene->Release();
        Hidden::gSceneManagerState->mCurrentScene.reset();
    }
}

/// get the current scene
ScenePtr SceneManager::CurrentScene()
{
    L_ASSERT(Hidden::gSceneManagerState);
    return Hidden::gSceneManagerState->mCurrentScene;
}

/// list the component types that have a maker, sorted by their name
std::vector<SceneManager::ComponentType> SceneManager::ListComponentTypes()
{
    std::vector<ComponentType> types;
    for (const auto &[type, entry] : Hidden::GetComponentMakers())
    {
        types.push_back({ type, entry.mName });
    }
    std::sort(types.begin(), types.end(), [](const ComponentType &a, const ComponentType &b) { return a.mName < b.mName; });
    return types;
}

/// make a component of a specific type, the entity that asks for it owns it, null when the type has no maker
ComponentPtr SceneManager::CreateComponent(const EngineWeakPtr &engine, const EntityWeakPtr &entity, Hash type)
{
    const auto &makers = Hidden::GetComponentMakers();
    auto it = makers.find(type);
    if (it == makers.end())
    {
        return {};
    }
    return it->second.mMaker(engine, entity);
}

/// get all components of type from the current scene
Components SceneManager::GetComponents(Hash type)
{
    L_ASSERT(Hidden::gSceneManagerState);

    if (Hidden::gSceneManagerState->mCurrentScene)
    {
        return Hidden::gSceneManagerState->mCurrentScene->GetComponents(type);
    }
    return {};
}

/// called on state change
void SceneManager::OnState(Application::State newState)
{
    L_ASSERT(Hidden::gSceneManagerState);

    // the copy keeps the scene alive when a component unloads it from its call
    if (ScenePtr scene = Hidden::gSceneManagerState->mCurrentScene)
    {
        scene->OnState(newState);
    }
}

/// run application
void SceneManager::Run()
{
    L_ASSERT(Hidden::gSceneManagerState);

    // the copy keeps the scene alive when a component unloads it from its call
    if (ScenePtr scene = Hidden::gSceneManagerState->mCurrentScene)
    {
        scene->Run();
    }
}

/// run the current scene at the fixed step
void SceneManager::FixedRun()
{
    L_ASSERT(Hidden::gSceneManagerState);

    // the copy keeps the scene alive when a component unloads it from its call
    if (ScenePtr scene = Hidden::gSceneManagerState->mCurrentScene)
    {
        scene->FixedRun();
    }
}

/// show the moving bodies of the current scene a fraction of a step past the last fixed step
void SceneManager::Interpolate(float fraction)
{
    L_ASSERT(Hidden::gSceneManagerState);
    if (ScenePtr scene = Hidden::gSceneManagerState->mCurrentScene)
    {
        scene->Interpolate(fraction);
    }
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

/// whether a snapshot is held
bool SceneManager::HasSnapshot()
{
    return !Hidden::gSceneManagerState->mSceneState.empty();
}
#endif
