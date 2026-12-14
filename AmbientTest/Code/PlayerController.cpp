//==============================================================================================================================================================================
/// \file
/// \brief     player controller, rolls the ball of the player with the keyboard or a gamepad
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================

#include "PlayerController.h"

#include "lCollider.h"
#include "lInput.h"
#include "lPhysics.h"
#include "lRigidbody.h"
#include "lScene.h"
#include "lSceneManager.h"
#include "lTransform.h"

/// \cond
#include <algorithm>
#include <cmath>
/// \endcond

DEFINE_COMPONENT_TYPEINFO(PlayerController);

/// the time of the frame, or of the fixed step while one runs, of the application of an entity
static float DeltaTimeOf(const Lumen::EntityWeakPtr &entity)
{
    Lumen::EntityPtr locked = entity.lock();
    return locked ? locked->GetApplication().DeltaTime() : 0.f;
}

/// how much farther than the radius of the ball the ground still counts as under it, in meters
static constexpr float cGroundDistance = 0.1f;

/// the slowest impact that rumbles, a fraction of RumbleImpact
static constexpr float cRumbleThreshold = 0.25f;

/// how long an impact rumbles, in seconds
static constexpr float cRumbleDuration = 0.15f;

/// constructs a player controller
PlayerController::PlayerController(const Lumen::EntityWeakPtr &entity) : Behavior(Type(), Name(), entity) {}

/// creates a smart pointer version of the player controller component
Lumen::ComponentPtr PlayerController::MakePtr(const Lumen::EngineWeakPtr &engine, const Lumen::EntityWeakPtr &entity)
{
    return Lumen::ComponentPtr(new PlayerController(entity));
}

/// remember where the ball starts
void PlayerController::Start()
{
    if (Lumen::EntityPtr entity = Entity().lock())
    {
        if (Lumen::TransformPtr transform = entity->Transform().lock())
        {
            mStartPosition = transform->GetWorldPosition();
        }
    }
}

/// read the jump button once per frame, a frame may run no fixed step or several, and stop the rumble when its time is over
void PlayerController::Update()
{
    if (Lumen::Input::GetButtonDown(Lumen::Input::Button::Jump))
    {
        mJumpPressed = true;
    }
    if (mRumbleTime > 0.f)
    {
        mRumbleTime -= DeltaTimeOf(Entity());
        if (mRumbleTime <= 0.f)
        {
            Lumen::Input::SetGamepadVibration(0, 0.f, 0.f);
        }
    }
}

/// push, jump and respawn, at the fixed step
void PlayerController::FixedUpdate()
{
    Lumen::EntityPtr entity = Entity().lock();
    if (!entity)
    {
        return;
    }
    Lumen::TransformPtr transform = entity->Transform().lock();
    Lumen::RigidbodyPtr body = entity->GetComponent<Lumen::Rigidbody>().lock();
    if (!transform || !body)
    {
        return;
    }

    // fallen off: back to the start, at rest
    if (transform->GetWorldPosition().y < mRespawnHeight)
    {
        transform->SetWorldPosition(mStartPosition);
        body->SetVelocity(Lumen::Math::Vector3(0.f, 0.f, 0.f));
        body->SetAngularVelocity(Lumen::Math::Vector3(0.f, 0.f, 0.f));
        mJumpPressed = false;
        return;
    }

    // the directions of the input across the ground: forward is where the camera looks, without its tilt
    Lumen::Math::Vector3 forward(0.f, 0.f, 1.f);
    if (Lumen::ScenePtr scene = Lumen::SceneManager::CurrentScene())
    {
        if (Lumen::EntityPtr camera = scene->FindEntity(mCamera.Get()).lock())
        {
            if (Lumen::TransformPtr cameraTransform = camera->Transform().lock())
            {
                Lumen::Math::Vector3 cameraForward = cameraTransform->Forward();
                cameraForward.y = 0.f;
                if (cameraForward.Normalize())
                {
                    forward = cameraForward;
                }
            }
        }
    }
    const Lumen::Math::Vector3 right = Lumen::Math::Vector3(0.f, 1.f, 0.f).Cross(forward);

    // push along the input, at most one unit of it, while the ball rolls slower than the top speed along it
    Lumen::Math::Vector3 push = right * Lumen::Input::GetAxis(Lumen::Input::Axis::Horizontal) + forward * Lumen::Input::GetAxis(Lumen::Input::Axis::Vertical);
    const float amount = push.Length();
    if (amount > 1.f)
    {
        push = push / amount;
    }
    Lumen::Math::Vector3 direction = push;
    if (direction.Normalize() && (body->GetVelocity().Dot(direction) < mMaxSpeed))
    {
        body->AddForce(push * mForce.Get());
    }

    // jump when the ground is right under the ball
    if (mJumpPressed)
    {
        mJumpPressed = false;
        if (IsGrounded(entity))
        {
            Lumen::Math::Vector3 velocity = body->GetVelocity();
            velocity.y = (std::max)(velocity.y, mJumpSpeed.Get());
            body->SetVelocity(velocity);
        }
    }
}

/// rumble the gamepad when the ball hits something hard, more for a harder hit
void PlayerController::OnCollisionEnter(const Lumen::Physics::Collision &collision)
{
    if (mRumbleImpact <= 0.f)
    {
        return;
    }
    const float strength = (std::min)(std::abs(collision.mRelativeVelocity.Dot(collision.mNormal)) / mRumbleImpact, 1.f);
    if (strength >= cRumbleThreshold)
    {
        Lumen::Input::SetGamepadVibration(0, strength, strength * 0.5f);
        mRumbleTime = cRumbleDuration;
    }
}

/// stop the rumble
void PlayerController::OnDestroy()
{
    if (mRumbleTime > 0.f)
    {
        Lumen::Input::SetGamepadVibration(0, 0.f, 0.f);
        mRumbleTime = 0.f;
    }
}

/// whether a ray down from the center of the ball finds the ground just under it
bool PlayerController::IsGrounded(const Lumen::EntityPtr &entity) const
{
    Lumen::TransformPtr transform = entity->Transform().lock();
    if (!transform)
    {
        return false;
    }
    float radius = 0.5f;
    if (Lumen::SphereColliderPtr collider = entity->GetComponent<Lumen::SphereCollider>().lock())
    {
        const Lumen::Math::Vector3 &scale = transform->GetScale();
        radius = collider->mRadius * (std::max)({ std::abs(scale.x), std::abs(scale.y), std::abs(scale.z) });
    }
    const Lumen::Math::Ray ray(transform->GetWorldPosition(), Lumen::Math::Vector3(0.f, -1.f, 0.f));
    return Lumen::Physics::Raycast(ray, radius + cGroundDistance, Entity()).has_value();
}
