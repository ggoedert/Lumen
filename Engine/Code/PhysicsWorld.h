//==============================================================================================================================================================================
/// \file
/// \brief     physics world interface, the bodies of the entities of a scene in a Jolt physics system
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================
#pragma once

#include "lCollider.h"
#include "lJoltLib.h"
#include "lPhysics.h"
#include "lRigidbody.h"

/// \cond
#include <map>
#include <mutex>
#include <unordered_map>
#include <vector>
/// \endcond

/// Lumen Physics namespace
namespace Lumen::Physics
{
    /// World class, the physics world of a scene: an entity with colliders is a body of it, made, changed and removed to match the entities before each step
    class World
    {
        CLASS_NO_COPY_MOVE(World);

    public:
        /// constructs an empty world
        World();

        /// destroys the world and its bodies
        ~World();

        /// sync bodies before fixed updates: recreate on collider, Rigidbody or scale changes; move with entities, moving kinematic bodies over the step
        void Sync(const std::vector<EntityPtr> &entities, float deltaTime);

        /// step the world, move the entities of the dynamic bodies, and give the collisions that began and ended to the behaviors of their entities
        void Step(float deltaTime);

        /// interpolate dynamic bodies between fixed steps for smooth frame updates, called after fixed steps, before updates, leave moved entities untouched
        void Interpolate(float fraction);

        /// put the entities shown between two steps back at the places of their bodies, before the fixed updates of a step
        void Restore();

        /// remove the bodies, the scene is released: a step that is giving its collisions stops
        void Release();

        /// cast a ray, the nearest hit within a distance, skipping an entity
        [[nodiscard]] std::optional<RaycastHit> Raycast(const Math::Ray &ray, float maxDistance, const EntityWeakPtr &ignore) const;

        /// the interface to the bodies, for a Rigidbody
        [[nodiscard]] JPH::BodyInterface &GetBodyInterface();

    private:
        /// what a body is made of, it is made again when this changes
        struct BodyKey
        {
            /// the colliders and the rigidbody
            std::vector<const Component *> mComponents;

            /// the values of their shapes and of the rigidbody, and the scale of the entity
            std::vector<float> mValues;

            /// whether body made of this is made of the other: the same components, and values that differ only by the rounding of a scale taken from a world matrix that turns
            [[nodiscard]] bool Matches(const BodyKey &other) const;
        };

        /// the body of an entity
        struct Body
        {
            /// the entity
            EntityWeakPtr mEntity;

            /// the rigidbody, none for a static body without one
            RigidbodyWeakPtr mRigidbody;

            /// the body in the system
            JPH::BodyID mId;

            /// how it moves
            JPH::EMotionType mMotion = JPH::EMotionType::Static;

            /// what it is made of
            BodyKey mKey;

            /// the place of the entity in the world when the body was put there or moved it
            Math::Vector3 mPosition;
            Math::Quaternion mRotation;

            /// the place of the entity before the last step, an interpolated body is shown from there toward its place
            Math::Vector3 mPreviousPosition;
            Math::Quaternion mPreviousRotation;

            /// the place the entity is shown at between two steps, read back from it, while mShown
            Math::Vector3 mShownPosition;
            Math::Quaternion mShownRotation;

            /// whether the entity is shown between two steps, away from the place of its body
            bool mShown = false;

            /// whether the entity was found in the last sync
            bool mSeen = false;
        };

        /// a contact that began or ended, from a thread of the step
        struct ContactEvent
        {
            /// whether it began
            bool mAdded = false;

            /// the two bodies
            JPH::BodyID mBody1;
            JPH::BodyID mBody2;

            /// a point of the contact, its normal from body 1 to body 2, and the velocity of body 2 minus the velocity of body 1, when it began
            Math::Vector3 mPoint;
            Math::Vector3 mNormal;
            Math::Vector3 mRelativeVelocity;
        };

        /// the contact listener, the step calls it from its threads, it keeps the events for the end of the step
        class ContactListener : public JPH::ContactListener
        {
        public:
            /// a contact began
            void OnContactAdded(const JPH::Body &body1, const JPH::Body &body2, const JPH::ContactManifold &manifold, JPH::ContactSettings &settings) override;

            /// a contact ended
            void OnContactRemoved(const JPH::SubShapeIDPair &pair) override;

            /// take the events
            [[nodiscard]] std::vector<ContactEvent> TakeEvents();

        private:
            /// the events, and their lock
            std::mutex mMutex;
            std::vector<ContactEvent> mEvents;
        };

        /// make the body of an entity from its colliders and rigidbody, false when it can not be made
        bool MakeBody(const EntityPtr &entity, const std::vector<ColliderPtr> &colliders, const RigidbodyPtr &rigidbody, BodyKey key, const Math::Vector3 &scale,
            const Math::Vector3 &position, const Math::Quaternion &rotation, const JPH::Vec3 &velocity, const JPH::Vec3 &angularVelocity);

        /// remove the body of an entity from the system, its contacts end without a call
        void RemoveBody(Body &body);

        /// the entity of a body, none when the body is not of this world
        [[nodiscard]] EntityPtr FindEntity(const JPH::BodyID &id) const;

        /// whether a body is a kinematic or dynamic body of this world that sleeps
        [[nodiscard]] bool IsAsleep(const JPH::BodyID &id) const;

        /// the system
        JPH::PhysicsSystem mSystem;

        /// the contact listener
        ContactListener mContactListener;

        /// the bodies, by their entity
        std::unordered_map<const Entity *, Body> mBodies;

        /// the entities of the bodies, by the body
        std::unordered_map<JPH::uint32, const Entity *> mEntities;

        /// the contact of a pair of bodies
        struct Contact
        {
            /// the count of its touching parts, the pair touches while it is above 0
            int mCount = 0;

            /// whether its contacts were removed because a body went to sleep, it still touches
            bool mAsleep = false;
        };

        /// the contacts of the pairs of bodies that touch, the lower body first
        std::map<std::pair<JPH::uint32, JPH::uint32>, Contact> mContacts;

        /// whether the scene released the world
        bool mReleased = false;
    };
}
