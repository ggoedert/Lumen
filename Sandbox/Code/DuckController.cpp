//==============================================================================================================================================================================
/// \file
/// \brief     duck controller, drives the duck over the ground with the keyboard or a gamepad
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================

#include "DuckController.h"

#include "lInput.h"
#include "lPhysics.h"
#include "lRigidbody.h"
#include "lTransform.h"

/// \cond
#include <algorithm>
/// \endcond

DEFINE_COMPONENT_TYPEINFO(DuckController);

/// how far below its origin the duck still stands on the ground
static constexpr float cGroundDistance = 0.1f;

/// constructs a duck controller
DuckController::DuckController(const Lumen::EntityWeakPtr &entity) : Behavior(Type(), Name(), entity) {}

/// creates a smart pointer version of the duck controller component
Lumen::ComponentPtr DuckController::MakePtr(const Lumen::EngineWeakPtr &engine, const Lumen::EntityWeakPtr &entity)
{
    return Lumen::ComponentPtr(new DuckController(entity));
}

/// read the jump button once per frame, a frame may run no fixed step or several
void DuckController::Update()
{
    if (Lumen::Input::GetButtonDown(Lumen::Input::Button::Jump))
    {
        mJumpPressed = true;
    }
}

/// drive, turn and jump, at the fixed step
void DuckController::FixedUpdate()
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
    const float deltaTime = entity->GetApplication().DeltaTime();

    // turn about the vertical axis, the world turns the body with the entity
    const float turn = Lumen::Input::GetAxis(Lumen::Input::Axis::Horizontal);
    if (turn != 0.f)
    {
        transform->Rotate(0.f, turn * mTurnSpeed * deltaTime, 0.f);
    }

    // change the velocity across the ground toward the one it is driven at, by at most the acceleration, and keep the vertical one to fall and jump
    Lumen::Math::Vector3 forward = transform->Forward();
    forward.y = 0.f;
    forward.Normalize();
    const Lumen::Math::Vector3 target = forward * (Lumen::Input::GetAxis(Lumen::Input::Axis::Vertical) * mSpeed);
    Lumen::Math::Vector3 velocity = body->GetVelocity();
    Lumen::Math::Vector3 change(target.x - velocity.x, 0.f, target.z - velocity.z);
    const float length = change.Length();
    const float maxChange = mAcceleration * deltaTime;
    if (length > maxChange)
    {
        change = change * (maxChange / length);
    }
    velocity = velocity + change;

    // jump when the ground is right under the duck
    if (mJumpPressed)
    {
        mJumpPressed = false;
        const Lumen::Math::Vector3 origin = transform->GetWorldPosition() + Lumen::Math::Vector3(0.f, cGroundDistance, 0.f);
        if (Lumen::Physics::Raycast(Lumen::Math::Ray(origin, Lumen::Math::Vector3(0.f, -1.f, 0.f)), 2.f * cGroundDistance, Entity()))
        {
            velocity.y = (std::max)(velocity.y, mJumpSpeed.Get());
        }
    }
    body->SetVelocity(velocity);
}
