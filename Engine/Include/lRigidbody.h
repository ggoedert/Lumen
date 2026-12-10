//==============================================================================================================================================================================
/// \file
/// \brief     rigidbody interface, makes the body of the colliders of its entity move
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================
#pragma once

#include "lComponent.h"
#include "lMath.h"

/// Lumen namespace
namespace Lumen
{
    CLASS_PTR_DEF(Rigidbody);
    CLASS_WEAK_PTR_DEF(Rigidbody);

    /// Rigidbody class, dynamic moves via gravity/forces/collisions, kinematic follows entity and pushes dynamic, static stays fixed. Needs colliders, updates at fixed step
    class Rigidbody : public Component
    {
        CLASS_NO_DEFAULT_CTOR(Rigidbody);
        CLASS_NO_COPY_MOVE(Rigidbody);
        COMPONENT_TYPEINFO;
        friend class Physics::World;

    public:
        /// how the body moves
        enum class Motion { Static, Kinematic, Dynamic };

        /// creates a smart pointer version of the rigidbody component
        static ComponentPtr MakePtr(const EngineWeakPtr &engine, const EntityWeakPtr &entity);

        /// destructor
        ~Rigidbody() override;

        /// add a force, in newtons, through the center of mass, for the next fixed step: add it in FixedUpdate
        void AddForce(const Math::Vector3 &force);

        /// add an impulse, in newton seconds, through the center of mass, it changes the velocity at once
        void AddImpulse(const Math::Vector3 &impulse);

        /// add a torque, in newton meters, for the next fixed step
        void AddTorque(const Math::Vector3 &torque);

        /// the velocity, in meters per second
        [[nodiscard]] Math::Vector3 GetVelocity() const;

        /// set the velocity
        void SetVelocity(const Math::Vector3 &velocity);

        /// the angular velocity, in radians per second, about each axis of the world
        [[nodiscard]] Math::Vector3 GetAngularVelocity() const;

        /// set the angular velocity
        void SetAngularVelocity(const Math::Vector3 &velocity);

        /// move to a position of the world: a kinematic body moves there over the next fixed step and pushes what is in the way, another body is put there
        void MovePosition(const Math::Vector3 &position);

        /// turn to a rotation of the world, like MovePosition
        void MoveRotation(const Math::Quaternion &rotation);

        /// whether the body exists now
        [[nodiscard]] bool HasBody() const;

        /// how the body moves
        Property<Motion> mMotion { *this, "Motion", Motion::Dynamic, { .mChoices = { "Static", "Kinematic", "Dynamic" } } };

        /// the mass, in kilograms, of a dynamic body
        Property<float> mMass { *this, "Mass", 1.f, { .mMin = 0.001f, .mMax = 1000000.f } };

        /// the friction of the surface, combined with the one of the other body as the square root of their product; a body without Rigidbody has 0.5
        Property<float> mFriction { *this, "Friction", 0.5f, { .mMin = 0.f, .mMax = 1.f } };

        /// the restitution of the surface, how much it bounces, the larger of the two bodies is used; a body without Rigidbody has 0
        Property<float> mRestitution { *this, "Restitution", 0.f, { .mMin = 0.f, .mMax = 1.f } };

        /// how much the velocity is slowed down, each second
        Property<float> mLinearDamping { *this, "LinearDamping", 0.f, { .mMin = 0.f, .mMax = 100.f } };

        /// how much the angular velocity is slowed down, each second
        Property<float> mAngularDamping { *this, "AngularDamping", 0.05f, { .mMin = 0.f, .mMax = 100.f } };

        /// how much gravity pulls the body, 0 is none
        Property<float> mGravityFactor { *this, "GravityFactor", 1.f, { .mMin = -10.f, .mMax = 10.f } };

        /// the body does not turn, collisions only move it
        Property<bool> mFreezeRotation { *this, "FreezeRotation", false };

        /// a dynamic body is shown between its last two fixed steps, so it moves at every frame when the frames are faster than the steps, a part of a step behind
        Property<bool> mInterpolate { *this, "Interpolate", true };

    private:
        /// constructs a rigidbody
        explicit Rigidbody(const EntityWeakPtr &entity);

        /// the world made the body, which starts with GetVelocity and GetAngularVelocity: the rigidbody reaches it and gives it the impulse added before
        void AttachBody(Physics::World &world, uint32_t body);

        /// the world removes the body of the rigidbody
        void DetachBody(const Physics::World &world);

        /// private implementation
        CLASS_PIMPL_DEF(Impl);
    };
}
