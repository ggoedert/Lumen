//==============================================================================================================================================================================
/// \file
/// \brief     rigidbody, the body of the colliders of its entity moves
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================

#include "lRigidbody.h"
#include "lTransform.h"
#include "PhysicsWorld.h"

using namespace Lumen;

DEFINE_COMPONENT_TYPEINFO(Rigidbody);

/// Lumen Hidden namespace
namespace Lumen::Hidden
{
    /// a vector of Jolt as a vector of Lumen
    static Math::Vector3 FromJolt(const JPH::Vec3 &v) { return Math::Vector3(v.GetX(), v.GetY(), v.GetZ()); }

    /// a vector of Lumen as a vector of Jolt
    static JPH::Vec3 ToJolt(const Math::Vector3 &v) { return JPH::Vec3(v.x, v.y, v.z); }
}

/// Rigidbody::Impl class
class Rigidbody::Impl
{
    CLASS_NO_DEFAULT_CTOR(Impl);
    CLASS_NO_COPY_MOVE(Impl);
    CLASS_PTR_UNIQUEMAKER(Impl);

public:
    /// constructs the implementation of a rigidbody
    explicit Impl(Rigidbody &owner) : mOwner(owner) {}

    /// destructor, the world removes the body at its next sync
    ~Impl() = default;

    /// add a force through the center of mass for the next fixed step, nothing before the body exists
    void AddForce(const Math::Vector3 &force)
    {
        if (mWorld)
        {
            mWorld->GetBodyInterface().AddForce(mBody, Hidden::ToJolt(force));
        }
    }

    /// add an impulse through the center of mass, kept until the body exists
    void AddImpulse(const Math::Vector3 &impulse)
    {
        if (mWorld)
        {
            mWorld->GetBodyInterface().AddImpulse(mBody, Hidden::ToJolt(impulse));
        }
        else
        {
            mPendingImpulse = mPendingImpulse + impulse;
        }
    }

    /// add a torque for the next fixed step, nothing before the body exists
    void AddTorque(const Math::Vector3 &torque)
    {
        if (mWorld)
        {
            mWorld->GetBodyInterface().AddTorque(mBody, Hidden::ToJolt(torque));
        }
    }

    /// the velocity of the body, or the one it will start with
    [[nodiscard]] Math::Vector3 GetVelocity() const
    {
        return mWorld ? Hidden::FromJolt(mWorld->GetBodyInterface().GetLinearVelocity(mBody)) : mPendingVelocity;
    }

    /// set the velocity of the body, or the one it will start with
    void SetVelocity(const Math::Vector3 &velocity)
    {
        if (mWorld)
        {
            mWorld->GetBodyInterface().SetLinearVelocity(mBody, Hidden::ToJolt(velocity));
        }
        else
        {
            mPendingVelocity = velocity;
        }
    }

    /// the angular velocity of the body, or the one it will start with
    [[nodiscard]] Math::Vector3 GetAngularVelocity() const
    {
        return mWorld ? Hidden::FromJolt(mWorld->GetBodyInterface().GetAngularVelocity(mBody)) : mPendingAngularVelocity;
    }

    /// set the angular velocity of the body, or the one it will start with
    void SetAngularVelocity(const Math::Vector3 &velocity)
    {
        if (mWorld)
        {
            mWorld->GetBodyInterface().SetAngularVelocity(mBody, Hidden::ToJolt(velocity));
        }
        else
        {
            mPendingAngularVelocity = velocity;
        }
    }

    /// move the entity to a position of the world, the world moves the body to it at the next fixed step
    void MovePosition(const Math::Vector3 &position)
    {
        if (EntityPtr entity = mOwner.Entity().lock())
        {
            if (TransformPtr transform = entity->Transform().lock())
            {
                transform->SetWorldPosition(position);
            }
        }
    }

    /// turn the entity to a rotation of the world, the world turns the body with it at the next fixed step
    void MoveRotation(const Math::Quaternion &rotation)
    {
        if (EntityPtr entity = mOwner.Entity().lock())
        {
            if (TransformPtr transform = entity->Transform().lock())
            {
                transform->SetWorldRotation(rotation);
            }
        }
    }

    /// whether the body exists now
    [[nodiscard]] bool HasBody() const { return mWorld != nullptr; }

    /// the world made the body: reach it, give a dynamic body the impulse added before, and forget what was kept for it
    void AttachBody(Physics::World &world, uint32_t body)
    {
        mWorld = &world;
        mBody = JPH::BodyID(body);
        JPH::BodyInterface &bodies = world.GetBodyInterface();
        if ((bodies.GetMotionType(mBody) == JPH::EMotionType::Dynamic) && !(mPendingImpulse == Math::Vector3(0.f, 0.f, 0.f)))
        {
            bodies.AddImpulse(mBody, Hidden::ToJolt(mPendingImpulse));
        }
        mPendingVelocity = Math::Vector3(0.f, 0.f, 0.f);
        mPendingAngularVelocity = Math::Vector3(0.f, 0.f, 0.f);
        mPendingImpulse = Math::Vector3(0.f, 0.f, 0.f);
    }

    /// the world removes the body, forget it when it is the one of that world
    void DetachBody(const Physics::World &world)
    {
        if (mWorld == &world)
        {
            mWorld = nullptr;
            mBody = JPH::BodyID();
        }
    }

private:
    /// the rigidbody of this implementation
    Rigidbody &mOwner;

    /// the world of the body, while the body exists
    Physics::World *mWorld = nullptr;

    /// the body in the world
    JPH::BodyID mBody;

    /// the velocity the body starts with, set before it exists
    Math::Vector3 mPendingVelocity;

    /// the angular velocity the body starts with, set before it exists
    Math::Vector3 mPendingAngularVelocity;

    /// the impulse added before the body exists, given to it when it is made
    Math::Vector3 mPendingImpulse;
};

//==============================================================================================================================================================================

/// constructs a rigidbody
Rigidbody::Rigidbody(const EntityWeakPtr &entity) : Component(Type(), Name(), entity), mImpl(Rigidbody::Impl::MakeUniquePtr(*this)) {}

/// destructor, the world removes the body at its next sync
Rigidbody::~Rigidbody() = default;

/// creates a smart pointer version of the rigidbody component
ComponentPtr Rigidbody::MakePtr(const EngineWeakPtr &engine, const EntityWeakPtr &entity)
{
    return ComponentPtr(new Rigidbody(entity));
}

/// add a force through the center of mass for the next fixed step
void Rigidbody::AddForce(const Math::Vector3 &force) { mImpl->AddForce(force); }

/// add an impulse through the center of mass
void Rigidbody::AddImpulse(const Math::Vector3 &impulse) { mImpl->AddImpulse(impulse); }

/// add a torque for the next fixed step
void Rigidbody::AddTorque(const Math::Vector3 &torque) { mImpl->AddTorque(torque); }

/// the velocity
Math::Vector3 Rigidbody::GetVelocity() const { return mImpl->GetVelocity(); }

/// set the velocity
void Rigidbody::SetVelocity(const Math::Vector3 &velocity) { mImpl->SetVelocity(velocity); }

/// the angular velocity
Math::Vector3 Rigidbody::GetAngularVelocity() const { return mImpl->GetAngularVelocity(); }

/// set the angular velocity
void Rigidbody::SetAngularVelocity(const Math::Vector3 &velocity) { mImpl->SetAngularVelocity(velocity); }

/// move to a position of the world
void Rigidbody::MovePosition(const Math::Vector3 &position) { mImpl->MovePosition(position); }

/// turn to a rotation of the world
void Rigidbody::MoveRotation(const Math::Quaternion &rotation) { mImpl->MoveRotation(rotation); }

/// whether the body exists now
bool Rigidbody::HasBody() const { return mImpl->HasBody(); }

/// the world made the body
void Rigidbody::AttachBody(Physics::World &world, uint32_t body) { mImpl->AttachBody(world, body); }

/// the world removes the body
void Rigidbody::DetachBody(const Physics::World &world) { mImpl->DetachBody(world); }
