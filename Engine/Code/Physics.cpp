//==============================================================================================================================================================================
/// \file
/// \brief     physics, Jolt Physics and the world of each scene
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================

#include "PhysicsWorld.h"
#include "lDebugLog.h"
#include "lEntity.h"
#include "lScene.h"
#include "lSceneManager.h"
#include "lTransform.h"

/// \cond
#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <memory>
#include <thread>
/// \endcond

using namespace Lumen;
using namespace Lumen::Physics;

/// Lumen Physics Hidden namespace
namespace Lumen::Physics::Hidden
{
    /// the object layer of the static bodies, they collide only with moving ones
    constexpr JPH::ObjectLayer cStaticLayer = 0;

    /// the object layer of the kinematic and dynamic bodies
    constexpr JPH::ObjectLayer cMovingLayer = 1;

    /// the count of the layers, each object layer has a broad phase layer of the same number
    constexpr JPH::uint cLayerCount = 2;

    /// the broad phase layer of each object layer
    class BroadPhaseLayers final : public JPH::BroadPhaseLayerInterface
    {
    public:
        /// the count of the broad phase layers
        [[nodiscard]] JPH::uint GetNumBroadPhaseLayers() const override { return cLayerCount; }

        /// the broad phase layer of an object layer
        [[nodiscard]] JPH::BroadPhaseLayer GetBroadPhaseLayer(JPH::ObjectLayer layer) const override
        {
            return JPH::BroadPhaseLayer(static_cast<JPH::BroadPhaseLayer::Type>(layer));
        }

#if defined(JPH_EXTERNAL_PROFILE) || defined(JPH_PROFILE_ENABLED)
        /// the name of a broad phase layer
        [[nodiscard]] const char *GetBroadPhaseLayerName(JPH::BroadPhaseLayer layer) const override
        {
            return (layer.GetValue() == cStaticLayer) ? "Static" : "Moving";
        }
#endif
    };

    /// whether an object layer collides with a broad phase layer
    class ObjectVsBroadPhaseLayers final : public JPH::ObjectVsBroadPhaseLayerFilter
    {
    public:
        /// a static body collides only with moving ones
        [[nodiscard]] bool ShouldCollide(JPH::ObjectLayer layer, JPH::BroadPhaseLayer broadPhaseLayer) const override
        {
            return (layer == cMovingLayer) || (broadPhaseLayer.GetValue() == cMovingLayer);
        }
    };

    /// whether two object layers collide
    class ObjectLayerPairs final : public JPH::ObjectLayerPairFilter
    {
    public:
        /// two static bodies never collide
        [[nodiscard]] bool ShouldCollide(JPH::ObjectLayer layer1, JPH::ObjectLayer layer2) const override
        {
            return (layer1 == cMovingLayer) || (layer2 == cMovingLayer);
        }
    };

    /// what the worlds share
    struct PhysicsState
    {
        /// the memory of a step
        std::unique_ptr<JPH::TempAllocatorImpl> mTempAllocator;

        /// the threads of a step
        std::unique_ptr<JPH::JobSystemThreadPool> mJobSystem;

        /// the layers
        BroadPhaseLayers mBroadPhaseLayers;
        ObjectVsBroadPhaseLayers mObjectVsBroadPhaseLayers;
        ObjectLayerPairs mObjectLayerPairs;
    };

    /// physics state, from Initialize to Shutdown
    static std::unique_ptr<PhysicsState> gPhysicsState;

    /// the memory of a step, 16 MB
    constexpr JPH::uint cTempAllocatorSize = 16 * 1024 * 1024;

    /// the limits of a world: bodies, pairs of bodies whose boxes overlap, and contacts
    constexpr JPH::uint cMaxBodies = 65536;
    constexpr JPH::uint cMaxBodyPairs = 65536;
    constexpr JPH::uint cMaxContactConstraints = 10240;

    /// the smallest size of a shape, a smaller one is made this size
    constexpr float cMinShapeSize = 0.001f;

    /// the friction of a body without a Rigidbody
    constexpr float cStaticFriction = 0.5f;

    /// the messages of Jolt go to the log
    static void Trace(const char *format, ...)
    {
        char buffer[1024];
        va_list arguments;
        va_start(arguments, format);
        std::vsnprintf(buffer, sizeof(buffer), format, arguments);
        va_end(arguments);
        DebugLog::Info("Jolt: {}", buffer);
    }

    /// a vector of Jolt as a vector of Lumen
    static Math::Vector3 FromJolt(const JPH::Vec3 &v) { return Math::Vector3(v.GetX(), v.GetY(), v.GetZ()); }

    /// a vector of Lumen as a vector of Jolt
    static JPH::Vec3 ToJolt(const Math::Vector3 &v) { return JPH::Vec3(v.x, v.y, v.z); }

    /// a rotation of Lumen as a rotation of Jolt, with a unit length
    static JPH::Quat ToJolt(const Math::Quaternion &q)
    {
        const JPH::Quat rotation(q.x, q.y, q.z, q.w);
        return (rotation.LengthSq() > 0.f) ? rotation.Normalized() : JPH::Quat::sIdentity();
    }

    /// the scale of a world matrix, the length of each axis
    static Math::Vector3 WorldScale(const Math::Matrix44 &world)
    {
        return Math::Vector3(world.Row3(0).Length(), world.Row3(1).Length(), world.Row3(2).Length());
    }

    /// a rotation a fraction of the way from one to another, along the shorter way, normalized: near enough to a slerp for the turn of a step
    static Math::Quaternion Blend(const Math::Quaternion &from, const Math::Quaternion &to, float fraction)
    {
        const float sign = ((from.x * to.x + from.y * to.y + from.z * to.z + from.w * to.w) < 0.f) ? -1.f : 1.f;
        Math::Quaternion blend(from.x + (sign * to.x - from.x) * fraction, from.y + (sign * to.y - from.y) * fraction,
            from.z + (sign * to.z - from.z) * fraction, from.w + (sign * to.w - from.w) * fraction);
        blend.Normalize();
        return blend;
    }

    /// make the shape of a collider, scaled
    static JPH::ShapeRefC MakeShape(const Shape &shape, const Math::Vector3 &scale)
    {
        switch (shape.mKind)
        {
        case Shape::Kind::Box:
        {
            const JPH::Vec3 halfExtent((std::max)(std::abs(shape.mSize.x * scale.x) * 0.5f, cMinShapeSize),
                (std::max)(std::abs(shape.mSize.y * scale.y) * 0.5f, cMinShapeSize), (std::max)(std::abs(shape.mSize.z * scale.z) * 0.5f, cMinShapeSize));
            return new JPH::BoxShape(halfExtent, (std::min)(JPH::cDefaultConvexRadius, halfExtent.ReduceMin()));
        }

        case Shape::Kind::Sphere:
            return new JPH::SphereShape((std::max)(shape.mRadius * (std::max)({ scale.x, scale.y, scale.z }), cMinShapeSize));

        case Shape::Kind::Capsule:
        {
            // a capsule whose height is not above its diameter is a sphere
            const float radius = (std::max)(shape.mRadius * (std::max)(scale.x, scale.z), cMinShapeSize);
            const float halfHeight = shape.mHeight * scale.y * 0.5f - radius;
            if (halfHeight < cMinShapeSize)
            {
                return new JPH::SphereShape(radius);
            }
            return new JPH::CapsuleShape(halfHeight, radius);
        }

        case Shape::Kind::Infinite:
            break;
        }
        return nullptr;
    }
}

//==============================================================================================================================================================================

/// initialize physics
void Physics::Initialize()
{
    L_ASSERT(!Hidden::gPhysicsState);
    JPH::RegisterDefaultAllocator();
    JPH::Trace = Hidden::Trace;
    L_CHECK_MSG(JPH::VerifyJoltVersionID(), "Jolt Physics was built with other features than lJoltLib.h defines");
    JPH::Factory::sInstance = new JPH::Factory();
    JPH::RegisterTypes();

    // the step uses every core but the one of the main thread, which waits for it
    Hidden::gPhysicsState = std::make_unique<Hidden::PhysicsState>();
    Hidden::gPhysicsState->mTempAllocator = std::make_unique<JPH::TempAllocatorImpl>(Hidden::cTempAllocatorSize);
    const int threads = (std::max)(1, static_cast<int>(std::thread::hardware_concurrency()) - 1);
    Hidden::gPhysicsState->mJobSystem = std::make_unique<JPH::JobSystemThreadPool>(JPH::cMaxPhysicsJobs, JPH::cMaxPhysicsBarriers, threads);
}

/// shutdown physics
void Physics::Shutdown()
{
    if (!Hidden::gPhysicsState)
    {
        return;
    }
    Hidden::gPhysicsState.reset();
    JPH::UnregisterTypes();
    delete JPH::Factory::sInstance;
    JPH::Factory::sInstance = nullptr;
}

/// cast a ray in the world of the current scene
std::optional<RaycastHit> Physics::Raycast(const Math::Ray &ray, float maxDistance, const EntityWeakPtr &ignore)
{
    const ScenePtr scene = SceneManager::CurrentScene();
    const World *world = scene ? scene->GetPhysicsWorld() : nullptr;
    return world ? world->Raycast(ray, maxDistance, ignore) : std::nullopt;
}

//==============================================================================================================================================================================

/// a contact began
void World::ContactListener::OnContactAdded(const JPH::Body &body1, const JPH::Body &body2, const JPH::ContactManifold &manifold, JPH::ContactSettings &settings)
{
    ContactEvent event;
    event.mAdded = true;
    event.mBody1 = body1.GetID();
    event.mBody2 = body2.GetID();

    // the middle of the points of the contact
    const JPH::uint count = manifold.mRelativeContactPointsOn1.size();
    JPH::RVec3 point = manifold.mBaseOffset;
    if (count > 0)
    {
        JPH::Vec3 sum = JPH::Vec3::sZero();
        for (JPH::uint i = 0; i < count; i++)
        {
            sum += manifold.mRelativeContactPointsOn1[i];
        }
        point += sum / static_cast<float>(count);
    }
    event.mPoint = Hidden::FromJolt(point);
    event.mNormal = Hidden::FromJolt(manifold.mWorldSpaceNormal);
    event.mRelativeVelocity = Hidden::FromJolt(body2.GetLinearVelocity() - body1.GetLinearVelocity());

    std::lock_guard lock(mMutex);
    mEvents.push_back(event);
}

/// a contact ended
void World::ContactListener::OnContactRemoved(const JPH::SubShapeIDPair &pair)
{
    ContactEvent event;
    event.mBody1 = pair.GetBody1ID();
    event.mBody2 = pair.GetBody2ID();

    std::lock_guard lock(mMutex);
    mEvents.push_back(event);
}

/// take the events
std::vector<World::ContactEvent> World::ContactListener::TakeEvents()
{
    std::lock_guard lock(mMutex);
    return std::exchange(mEvents, {});
}

//==============================================================================================================================================================================

/// constructs an empty world
World::World()
{
    L_ASSERT(Hidden::gPhysicsState);
    const Hidden::PhysicsState &state = *Hidden::gPhysicsState;
    mSystem.Init(Hidden::cMaxBodies, 0, Hidden::cMaxBodyPairs, Hidden::cMaxContactConstraints, state.mBroadPhaseLayers, state.mObjectVsBroadPhaseLayers,
        state.mObjectLayerPairs);
    mSystem.SetGravity(JPH::Vec3(0.f, -cGravity, 0.f));
    mSystem.SetContactListener(&mContactListener);
}

/// destroys the world and its bodies
World::~World()
{
    Release();
}

/// make, change and remove the bodies to match the entities
void World::Sync(const std::vector<EntityPtr> &entities, float deltaTime)
{
    JPH::BodyInterface &bodies = mSystem.GetBodyInterface();
    for (auto &[entity, body] : mBodies)
    {
        body.mSeen = false;
    }

    for (const EntityPtr &entity : entities)
    {
        if (!entity)
        {
            continue;
        }
        std::vector<ColliderPtr> colliders;
        for (const ComponentWeakPtr &componentWeak : entity->GetAllComponents())
        {
            if (ComponentPtr component = componentWeak.lock(); component && Collider::IsCollider(*component))
            {
                colliders.push_back(std::static_pointer_cast<Collider>(component));
            }
        }
        TransformPtr transform = entity->Transform().lock();
        if (colliders.empty() || !transform)
        {
            continue;
        }
        const RigidbodyPtr rigidbody = entity->GetComponent<Rigidbody>().lock();
        Math::Matrix44 worldMatrix;
        transform->GetWorldMatrix(worldMatrix);
        const Math::Vector3 scale = Hidden::WorldScale(worldMatrix);
        const Math::Vector3 position = transform->GetWorldPosition();
        const Math::Quaternion rotation = transform->GetWorldRotation();

        // what the body is made of
        BodyKey key;
        for (const ColliderPtr &collider : colliders)
        {
            const Shape shape = collider->GetShape();
            key.mComponents.push_back(collider.get());
            key.mValues.insert(key.mValues.end(), { static_cast<float>(shape.mKind), shape.mCenter.x, shape.mCenter.y, shape.mCenter.z, shape.mSize.x,
                shape.mSize.y, shape.mSize.z, shape.mRadius, shape.mHeight });
        }
        if (rigidbody)
        {
            key.mComponents.push_back(rigidbody.get());
            key.mValues.insert(key.mValues.end(), { static_cast<float>(rigidbody->mMotion.Get()), rigidbody->mMass, rigidbody->mFriction,
                rigidbody->mRestitution, rigidbody->mLinearDamping, rigidbody->mAngularDamping, rigidbody->mGravityFactor,
                rigidbody->mFreezeRotation ? 1.f : 0.f });
        }
        key.mValues.insert(key.mValues.end(), { scale.x, scale.y, scale.z });

        JPH::Vec3 velocity = JPH::Vec3::sZero();
        JPH::Vec3 angularVelocity = JPH::Vec3::sZero();
        bool keepVelocity = false;
        if (auto bodyIt = mBodies.find(entity.get()); bodyIt != mBodies.end())
        {
            Body &body = bodyIt->second;
            const bool sameEntity = (body.mEntity.lock() == entity);
            if (sameEntity && body.mKey.Matches(key))
            {
                // a kinematic body moves to its entity over the step, another body is put where its entity was moved
                body.mSeen = true;
                if (body.mMotion == JPH::EMotionType::Kinematic)
                {
                    bodies.MoveKinematic(body.mId, Hidden::ToJolt(position), Hidden::ToJolt(rotation), deltaTime);
                }
                else if (!(position == body.mPosition) || !(rotation == body.mRotation))
                {
                    bodies.SetPositionAndRotation(body.mId, Hidden::ToJolt(position), Hidden::ToJolt(rotation),
                        (body.mMotion == JPH::EMotionType::Dynamic) ? JPH::EActivation::Activate : JPH::EActivation::DontActivate);

                    // a body put somewhere is not shown on its way there
                    body.mPreviousPosition = position;
                    body.mPreviousRotation = rotation;
                }
                body.mPosition = position;
                body.mRotation = rotation;
                continue;
            }

            // the body is made again, a moving one keeps its velocity
            if (sameEntity && (body.mMotion != JPH::EMotionType::Static))
            {
                velocity = bodies.GetLinearVelocity(body.mId);
                angularVelocity = bodies.GetAngularVelocity(body.mId);
                keepVelocity = true;
            }
            RemoveBody(body);
            mBodies.erase(bodyIt);
        }

        // a new body starts with the velocity set on its Rigidbody before the body existed
        if (rigidbody && !keepVelocity)
        {
            velocity = Hidden::ToJolt(rigidbody->GetVelocity());
            angularVelocity = Hidden::ToJolt(rigidbody->GetAngularVelocity());
        }
        MakeBody(entity, colliders, rigidbody, std::move(key), scale, position, rotation, velocity, angularVelocity);
    }

    // the bodies of the entities that are gone, or have no colliders
    for (auto bodyIt = mBodies.begin(); bodyIt != mBodies.end();)
    {
        if (!bodyIt->second.mSeen)
        {
            RemoveBody(bodyIt->second);
            bodyIt = mBodies.erase(bodyIt);
        }
        else
        {
            ++bodyIt;
        }
    }
}

/// step the world, move the entities of the dynamic bodies and give the collisions
void World::Step(float deltaTime)
{
    L_ASSERT(Hidden::gPhysicsState);
    if (mReleased)
    {
        return;
    }
    mSystem.Update(deltaTime, 1, Hidden::gPhysicsState->mTempAllocator.get(), Hidden::gPhysicsState->mJobSystem.get());

    // a dynamic body moves its entity, the place is read back from the entity so a sync finds it unmoved, and the place before the step is kept to
    // interpolate from
    JPH::BodyInterface &bodies = mSystem.GetBodyInterface();
    for (auto &[entityKey, body] : mBodies)
    {
        if (body.mMotion != JPH::EMotionType::Dynamic)
        {
            continue;
        }
        body.mPreviousPosition = body.mPosition;
        body.mPreviousRotation = body.mRotation;
        body.mShown = false;
        const EntityPtr entity = body.mEntity.lock();
        const TransformPtr transform = entity ? entity->Transform().lock() : nullptr;
        if (!transform)
        {
            continue;
        }
        JPH::RVec3 position;
        JPH::Quat rotation;
        bodies.GetPositionAndRotation(body.mId, position, rotation);
        transform->SetWorldPosition(Hidden::FromJolt(position));
        transform->SetWorldRotation(Math::Quaternion(rotation.GetX(), rotation.GetY(), rotation.GetZ(), rotation.GetW()));
        body.mPosition = transform->GetWorldPosition();
        body.mRotation = transform->GetWorldRotation();
    }

    // a pair of bodies touches while one of its parts touches: it begins with the first and ends with the last
    struct Delivery
    {
        EntityWeakPtr mEntity;
        Collision mCollision;
        bool mEnter = false;
    };
    std::vector<Delivery> deliveries;
    const auto deliver = [this, &deliveries](const ContactEvent &event)
    {
        const EntityPtr entity1 = FindEntity(event.mBody1);
        const EntityPtr entity2 = FindEntity(event.mBody2);
        if (entity1 && entity2)
        {
            // the normal goes from body 1 to body 2, each entity gets it from the other one toward itself
            deliveries.push_back({ entity1, Collision { entity2, event.mPoint, event.mNormal * -1.f, event.mRelativeVelocity }, event.mAdded });
            deliveries.push_back({ entity2, Collision { entity1, event.mPoint, event.mNormal, event.mRelativeVelocity * -1.f }, event.mAdded });
        }
    };
    for (const ContactEvent &event : mContactListener.TakeEvents())
    {
        const auto pair = std::minmax(event.mBody1.GetIndexAndSequenceNumber(), event.mBody2.GetIndexAndSequenceNumber());
        if (event.mAdded)
        {
            // a pair that touched when its bodies went to sleep touches again when they wake, it does not begin again
            Contact &contact = mContacts[pair];
            const bool asleep = std::exchange(contact.mAsleep, false);
            if ((++contact.mCount != 1) || asleep)
            {
                continue;
            }
        }
        else
        {
            // a pair is forgotten when one of its bodies is removed
            auto contactIt = mContacts.find(pair);
            if ((contactIt == mContacts.end()) || (--contactIt->second.mCount > 0))
            {
                continue;
            }

            // Jolt removes the contacts of a body that goes to sleep: the pair still touches, it is kept asleep
            if (IsAsleep(event.mBody1) || IsAsleep(event.mBody2))
            {
                contactIt->second.mAsleep = true;
                continue;
            }
            mContacts.erase(contactIt);
        }
        deliver(event);
    }

    // a pair asleep whose bodies woke without touching again has ended
    for (auto contactIt = mContacts.begin(); contactIt != mContacts.end();)
    {
        const JPH::BodyID body1(contactIt->first.first);
        const JPH::BodyID body2(contactIt->first.second);
        if (contactIt->second.mAsleep && !IsAsleep(body1) && !IsAsleep(body2))
        {
            ContactEvent event;
            event.mBody1 = body1;
            event.mBody2 = body2;
            deliver(event);
            contactIt = mContacts.erase(contactIt);
        }
        else
        {
            ++contactIt;
        }
    }

    // a behavior may destroy entities and components, and release the scene, which stops the deliveries
    for (const Delivery &delivery : deliveries)
    {
        const EntityPtr entity = delivery.mEntity.lock();
        if (!entity)
        {
            continue;
        }
        for (const ComponentWeakPtr &componentWeak : entity->GetAllComponents())
        {
            if (mReleased)
            {
                return;
            }
            if (ComponentPtr component = componentWeak.lock())
            {
                component->OnCollision(delivery.mCollision, delivery.mEnter);
            }
        }
    }
}

/// show the interpolating dynamic bodies a fraction of a step past their place before the last step, toward their place after it
void World::Interpolate(float fraction)
{
    if (mReleased)
    {
        return;
    }
    fraction = std::clamp(fraction, 0.f, 1.f);
    for (auto &[entityKey, body] : mBodies)
    {
        if (body.mMotion != JPH::EMotionType::Dynamic)
        {
            continue;
        }
        const RigidbodyPtr rigidbody = body.mRigidbody.lock();
        const EntityPtr entity = body.mEntity.lock();
        const TransformPtr transform = entity ? entity->Transform().lock() : nullptr;
        if (!rigidbody || !rigidbody->mInterpolate || !transform)
        {
            continue;
        }

        // an entity moved since by something else than the world stays where it was put, the next sync puts its body there
        const Math::Vector3 &expectedPosition = body.mShown ? body.mShownPosition : body.mPosition;
        const Math::Quaternion &expectedRotation = body.mShown ? body.mShownRotation : body.mRotation;
        if (!(transform->GetWorldPosition() == expectedPosition) || !(transform->GetWorldRotation() == expectedRotation))
        {
            body.mShown = false;
            continue;
        }

        // a body that did not move in the last step is already where it is shown
        if ((body.mPreviousPosition == body.mPosition) && (body.mPreviousRotation == body.mRotation))
        {
            continue;
        }

        // the place shown is read back from the entity, so the next frame and the next restore find it unmoved
        transform->SetWorldPosition(body.mPreviousPosition + (body.mPosition - body.mPreviousPosition) * fraction);
        transform->SetWorldRotation(Hidden::Blend(body.mPreviousRotation, body.mRotation, fraction));
        body.mShownPosition = transform->GetWorldPosition();
        body.mShownRotation = transform->GetWorldRotation();
        body.mShown = true;
    }
}

/// put the entities shown between two steps back at the places of their bodies
void World::Restore()
{
    for (auto &[entityKey, body] : mBodies)
    {
        if (!std::exchange(body.mShown, false))
        {
            continue;
        }
        const EntityPtr entity = body.mEntity.lock();
        const TransformPtr transform = entity ? entity->Transform().lock() : nullptr;

        // an entity moved since by something else than the world stays where it was put, the sync puts its body there
        if (!transform || !(transform->GetWorldPosition() == body.mShownPosition) || !(transform->GetWorldRotation() == body.mShownRotation))
        {
            continue;
        }

        // the place is read back from the entity, so the sync finds it unmoved
        transform->SetWorldPosition(body.mPosition);
        transform->SetWorldRotation(body.mRotation);
        body.mPosition = transform->GetWorldPosition();
        body.mRotation = transform->GetWorldRotation();
    }
}

/// remove the bodies
void World::Release()
{
    mReleased = true;
    for (auto &[entity, body] : mBodies)
    {
        RemoveBody(body);
    }
    mBodies.clear();
}

/// cast a ray, the nearest hit within a distance, skipping an entity
std::optional<RaycastHit> World::Raycast(const Math::Ray &ray, float maxDistance, const EntityWeakPtr &ignore) const
{
    Math::Vector3 direction = ray.mDirection;
    if (!direction.Normalize() || !(maxDistance > 0.f))
    {
        return std::nullopt;
    }
    const JPH::RRayCast cast { Hidden::ToJolt(ray.mOrigin), Hidden::ToJolt(direction * maxDistance) };

    // a body that is not found is no body to skip
    JPH::BodyID ignoreId;
    if (const EntityPtr ignoreEntity = ignore.lock())
    {
        if (auto bodyIt = mBodies.find(ignoreEntity.get()); bodyIt != mBodies.end())
        {
            ignoreId = bodyIt->second.mId;
        }
    }
    const JPH::IgnoreSingleBodyFilter filter(ignoreId);
    JPH::RayCastResult result;
    if (!mSystem.GetNarrowPhaseQuery().CastRay(cast, result, {}, {}, filter))
    {
        return std::nullopt;
    }
    const EntityPtr entity = FindEntity(result.mBodyID);
    if (!entity)
    {
        return std::nullopt;
    }

    RaycastHit hit;
    hit.mEntity = entity;
    hit.mDistance = result.mFraction * maxDistance;
    const JPH::RVec3 point = cast.GetPointOnRay(result.mFraction);
    hit.mPoint = Hidden::FromJolt(point);
    const JPH::BodyLockRead lock(mSystem.GetBodyLockInterface(), result.mBodyID);
    if (lock.Succeeded())
    {
        hit.mNormal = Hidden::FromJolt(lock.GetBody().GetWorldSpaceSurfaceNormal(result.mSubShapeID2, point));
    }
    return hit;
}

/// the interface to the bodies
JPH::BodyInterface &World::GetBodyInterface()
{
    return mSystem.GetBodyInterface();
}

/// make the body of an entity from its colliders and rigidbody
bool World::MakeBody(const EntityPtr &entity, const std::vector<ColliderPtr> &colliders, const RigidbodyPtr &rigidbody, BodyKey key,
    const Math::Vector3 &scale, const Math::Vector3 &position, const Math::Quaternion &rotation, const JPH::Vec3 &velocity, const JPH::Vec3 &angularVelocity)
{
    // one collider is its shape, moved to its center; several are the parts of a compound shape
    JPH::ShapeRefC shape;
    JPH::StaticCompoundShapeSettings compound;
    for (const ColliderPtr &collider : colliders)
    {
        const Shape colliderShape = collider->GetShape();
        const JPH::ShapeRefC part = Hidden::MakeShape(colliderShape, scale);
        const JPH::Vec3 center(colliderShape.mCenter.x * scale.x, colliderShape.mCenter.y * scale.y, colliderShape.mCenter.z * scale.z);
        if (colliders.size() > 1)
        {
            compound.AddShape(center, JPH::Quat::sIdentity(), part);
        }
        else if (center.IsNearZero(0.f))
        {
            shape = part;
        }
        else
        {
            const JPH::ShapeSettings::ShapeResult result = JPH::RotatedTranslatedShapeSettings(center, JPH::Quat::sIdentity(), part).Create();
            if (result.HasError())
            {
                DebugLog::Warning("Unable to make the body of entity '{}', {}", entity->Name(), result.GetError().c_str());
                return false;
            }
            shape = result.Get();
        }
    }
    if (colliders.size() > 1)
    {
        const JPH::ShapeSettings::ShapeResult result = compound.Create();
        if (result.HasError())
        {
            DebugLog::Warning("Unable to make the body of entity '{}', {}", entity->Name(), result.GetError().c_str());
            return false;
        }
        shape = result.Get();
    }

    // a collider without a Rigidbody is a static body
    JPH::EMotionType motion = JPH::EMotionType::Static;
    if (rigidbody)
    {
        switch (rigidbody->mMotion.Get())
        {
        case Rigidbody::Motion::Static:
            motion = JPH::EMotionType::Static;
            break;
        case Rigidbody::Motion::Kinematic:
            motion = JPH::EMotionType::Kinematic;
            break;
        case Rigidbody::Motion::Dynamic:
            motion = JPH::EMotionType::Dynamic;
            break;
        }
    }
    JPH::BodyCreationSettings settings(shape, Hidden::ToJolt(position), Hidden::ToJolt(rotation), motion,
        (motion == JPH::EMotionType::Static) ? Hidden::cStaticLayer : Hidden::cMovingLayer);
    settings.mFriction = rigidbody ? rigidbody->mFriction.Get() : Hidden::cStaticFriction;
    settings.mRestitution = rigidbody ? rigidbody->mRestitution.Get() : 0.f;
    if (rigidbody)
    {
        settings.mLinearDamping = rigidbody->mLinearDamping;
        settings.mAngularDamping = rigidbody->mAngularDamping;
        settings.mGravityFactor = rigidbody->mGravityFactor;
        settings.mOverrideMassProperties = JPH::EOverrideMassProperties::CalculateInertia;
        settings.mMassPropertiesOverride.mMass = rigidbody->mMass;
        if (rigidbody->mFreezeRotation)
        {
            settings.mAllowedDOFs = JPH::EAllowedDOFs::TranslationX | JPH::EAllowedDOFs::TranslationY | JPH::EAllowedDOFs::TranslationZ;
        }
        if (motion != JPH::EMotionType::Static)
        {
            settings.mLinearVelocity = velocity;
            settings.mAngularVelocity = rigidbody->mFreezeRotation ? JPH::Vec3::sZero() : angularVelocity;
        }
    }

    JPH::BodyInterface &bodies = mSystem.GetBodyInterface();
    const JPH::BodyID id = bodies.CreateAndAddBody(settings, (motion == JPH::EMotionType::Static) ? JPH::EActivation::DontActivate : JPH::EActivation::Activate);
    if (id.IsInvalid())
    {
        DebugLog::Warning("Unable to make the body of entity '{}', the world has {} bodies", entity->Name(), Hidden::cMaxBodies);
        return false;
    }

    Body body;
    body.mEntity = entity;
    body.mRigidbody = rigidbody;
    body.mId = id;
    body.mMotion = motion;
    body.mKey = std::move(key);
    body.mPosition = position;
    body.mRotation = rotation;
    body.mPreviousPosition = position;
    body.mPreviousRotation = rotation;
    body.mSeen = true;
    mEntities[id.GetIndexAndSequenceNumber()] = entity.get();
    mBodies.emplace(entity.get(), std::move(body));

    // the rigidbody reaches its body, what it was given before is given to the body
    if (rigidbody)
    {
        rigidbody->AttachBody(*this, id.GetIndexAndSequenceNumber());
    }
    return true;
}

/// remove the body of an entity from the system
void World::RemoveBody(Body &body)
{
    if (RigidbodyPtr rigidbody = body.mRigidbody.lock())
    {
        rigidbody->DetachBody(*this);
    }
    JPH::BodyInterface &bodies = mSystem.GetBodyInterface();
    bodies.RemoveBody(body.mId);
    bodies.DestroyBody(body.mId);

    const JPH::uint32 id = body.mId.GetIndexAndSequenceNumber();
    mEntities.erase(id);
    std::erase_if(mContacts, [id](const auto &contact) { return (contact.first.first == id) || (contact.first.second == id); });
}

/// the entity of a body
EntityPtr World::FindEntity(const JPH::BodyID &id) const
{
    auto entityIt = mEntities.find(id.GetIndexAndSequenceNumber());
    if (entityIt == mEntities.end())
    {
        return nullptr;
    }
    auto bodyIt = mBodies.find(entityIt->second);
    return (bodyIt != mBodies.end()) ? bodyIt->second.mEntity.lock() : nullptr;
}

/// whether a body is a kinematic or dynamic body of this world that sleeps, a static body never sleeps
bool World::IsAsleep(const JPH::BodyID &id) const
{
    auto entityIt = mEntities.find(id.GetIndexAndSequenceNumber());
    if (entityIt == mEntities.end())
    {
        return false;
    }
    auto bodyIt = mBodies.find(entityIt->second);
    return (bodyIt != mBodies.end()) && (bodyIt->second.mMotion != JPH::EMotionType::Static) && !mSystem.GetBodyInterface().IsActive(id);
}

/// whether a body made of this is made of the other
bool World::BodyKey::Matches(const BodyKey &other) const
{
    if ((mComponents != other.mComponents) || (mValues.size() != other.mValues.size()))
    {
        return false;
    }
    constexpr float cTolerance = 1e-4f;
    for (size_t i = 0; i < mValues.size(); i++)
    {
        if (std::abs(mValues[i] - other.mValues[i]) > cTolerance * (std::max)(1.f, std::abs(mValues[i])))
        {
            return false;
        }
    }
    return true;
}
