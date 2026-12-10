//==============================================================================================================================================================================
/// \file
/// \brief     scene manager interface
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================
#pragma once

#include "lApplication.h"
#include "lScene.h"

/// \cond
#include <functional>
#include <string>
#include <vector>
/// \endcond

/// Lumen namespace
namespace Lumen
{
    CLASS_WEAK_PTR_DEF(Engine);
    CLASS_PTR_DEF(Component);
    CLASS_WEAK_PTR_DEF(Component);
    CLASS_PTR_DEF(Entity);
    CLASS_WEAK_PTR_DEF(Entity);

    /// SceneManager namespace
    namespace SceneManager
    {
        /// component maker function type
        using ComponentMaker = std::function<ComponentPtr(const EngineWeakPtr &engine, const EntityWeakPtr &entity)>;

        /// initialize scene manager namespace
        void Initialize();

        /// shutdown scene manager namespace
        void Shutdown();

        /// register the maker of a component type, with the name of the type, two types can not have the same type hash
        void RegisterComponentMaker(HashType type, std::string_view name, const ComponentMaker &maker);

        /// load scene
        bool Load(ScenePtr scene);

        /// unload current scene
        void Unload();

        /// get the current scene
        [[nodiscard]] ScenePtr CurrentScene();

        /// a component type that has a maker, its type and its qualified class name
        struct ComponentType
        {
            /// type
            HashType mType;

            /// qualified class name ("Lumen::Camera", "SphereScript")
            std::string mName;
        };

        /// list the component types that have a maker, sorted by their name, the ones an entity can be given
        [[nodiscard]] std::vector<ComponentType> ListComponentTypes();

        /// make a component of a specific type, the entity that asks for it owns it, null when the type has no maker
        [[nodiscard]] ComponentPtr CreateComponent(const EngineWeakPtr &engine, const EntityWeakPtr &entity, Hash type);

        /// get all components of type from the current scene
        [[nodiscard]] Components GetComponents(Hash type);

        /// called on state change
        void OnState(Application::State newState);

        /// run the current scene, its entities, then draw them
        void Run();

        /// run the current scene at the fixed step, the application calls it zero or more times per frame before Run while the game plays
        void FixedRun();

        /// show moving bodies a fraction of a step past the last fixed step; the application calls it after fixed steps, before Run, while the game plays
        void Interpolate(float fraction);

#ifdef EDITOR
        /// capture current scene state
        void CaptureSnapshot();

        /// restore scene state from the last captured snapshot
        void RestoreSnapshot();

        /// whether a snapshot is held, the scene then has the state of a run and Stop restores it
        [[nodiscard]] bool HasSnapshot();
#endif
    }
}
