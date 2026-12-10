//==============================================================================================================================================================================
/// \file
/// \brief     physics interface, the rigid bodies of the entities that have colliders, simulated with Jolt Physics
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================
#pragma once

#include "lDefs.h"
#include "lMath.h"

/// \cond
#include <optional>
/// \endcond

/// Lumen namespace
namespace Lumen
{
    CLASS_PTR_DEF(Entity);
    CLASS_WEAK_PTR_DEF(Entity);

    /// Physics namespace: each scene has a world of its own, made at its first fixed step; an entity with colliders is a body of it, moved by its Rigidbody or static
    namespace Physics
    {
        /// the world of a scene, defined by the engine
        class World;

        /// the acceleration of gravity, along -Y, in meters per second squared
        inline constexpr float cGravity = 9.81f;

        /// a collision of an entity with another, given to the behaviors of both entities
        struct Collision
        {
            /// the other entity
            EntityWeakPtr mOther;

            /// a point of the contact in the world, when it began, zero when it ended
            Math::Vector3 mPoint;

            /// the normal of the contact, from the other entity toward this one, when it began, zero when it ended
            Math::Vector3 mNormal;

            /// the velocity of the other entity minus the velocity of this one, when it began, zero when it ended
            Math::Vector3 mRelativeVelocity;
        };

        /// what a ray hit
        struct RaycastHit
        {
            /// the entity hit
            EntityWeakPtr mEntity;

            /// the point hit, in the world
            Math::Vector3 mPoint;

            /// the normal of the surface at the point
            Math::Vector3 mNormal;

            /// the distance from the origin of the ray
            float mDistance = 0.f;
        };

        /// initialize physics, the engine calls it
        void Initialize();

        /// shutdown physics, the engine calls it after the scenes are gone
        void Shutdown();

        /// cast a ray in the current scene for the nearest hit within distance, skipping an entity (rays inside a collider hit it), nothing before the first fixed step
        [[nodiscard]] std::optional<RaycastHit> Raycast(const Math::Ray &ray, float maxDistance, const EntityWeakPtr &ignore = {});
    }
}
