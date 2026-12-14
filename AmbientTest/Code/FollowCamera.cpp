//==============================================================================================================================================================================
/// \file
/// \brief     follow camera, follows an entity from behind and above, smoothed
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================

#include "FollowCamera.h"

#include "lInput.h"
#include "lScene.h"
#include "lSceneManager.h"
#include "lTransform.h"

/// \cond
#include <cmath>
/// \endcond

DEFINE_COMPONENT_TYPEINFO(FollowCamera);

/// constructs a follow camera
FollowCamera::FollowCamera(const Lumen::EntityWeakPtr &entity) : Behavior(Type(), Name(), entity) {}

/// creates a smart pointer version of the follow camera component
Lumen::ComponentPtr FollowCamera::MakePtr(const Lumen::EngineWeakPtr &engine, const Lumen::EntityWeakPtr &entity)
{
    return Lumen::ComponentPtr(new FollowCamera(entity));
}

/// start from the direction the camera faces, and jump to its place
void FollowCamera::Start()
{
    if (Lumen::EntityPtr entity = Entity().lock())
    {
        if (Lumen::TransformPtr transform = entity->Transform().lock())
        {
            const Lumen::Math::Vector3 forward = transform->Forward();
            if ((forward.x != 0.f) || (forward.z != 0.f))
            {
                mYaw = Lumen::Math::ToDegrees(std::atan2(forward.x, forward.z));
            }
            mPosition = transform->GetWorldPosition();
        }
    }
    Follow(0.f, true);
}

/// turn about the target and follow it, once per frame, after the fixed steps moved it
void FollowCamera::Update()
{
    Lumen::EntityPtr entity = Entity().lock();
    const float deltaTime = entity ? entity->GetApplication().DeltaTime() : 0.f;
    float orbit = Lumen::Input::GamepadRightStick().x;
    if (Lumen::Input::IsKeyDown(Lumen::Input::Key::Q))
    {
        orbit -= 1.f;
    }
    if (Lumen::Input::IsKeyDown(Lumen::Input::Key::E))
    {
        orbit += 1.f;
    }
    mYaw += orbit * mOrbitSpeed * deltaTime;
    if (Lumen::Input::IsMouseButtonDown(Lumen::Input::MouseButton::Right))
    {
        mYaw += Lumen::Input::GetAxis(Lumen::Input::Axis::MouseX) * mMouseOrbit;
    }
    mYaw = std::remainder(mYaw, 360.f);
    Follow(deltaTime, false);
}

/// follow the target: move toward the place behind and above it, at once or smoothed, and look at it
void FollowCamera::Follow(float deltaTime, bool snap)
{
    Lumen::EntityPtr entity = Entity().lock();
    Lumen::ScenePtr scene = Lumen::SceneManager::CurrentScene();
    if (!entity || !scene)
    {
        return;
    }
    Lumen::TransformPtr transform = entity->Transform().lock();
    Lumen::EntityPtr target = scene->FindEntity(mTarget.Get()).lock();
    Lumen::TransformPtr targetTransform = target ? target->Transform().lock() : nullptr;
    if (!transform || !targetTransform)
    {
        return;
    }

    // the place behind the target, seen along the yaw, and above it; smoothed so it doesn't depend on the frame rate
    const float yaw = Lumen::Math::ToRadians(mYaw);
    const Lumen::Math::Vector3 targetPosition = targetTransform->GetWorldPosition();
    const Lumen::Math::Vector3 place = targetPosition + Lumen::Math::Vector3(-std::sin(yaw) * mDistance, mHeight, -std::cos(yaw) * mDistance);
    const float blend = snap ? 1.f : (1.f - std::exp(-mSmoothing * deltaTime));
    mPosition = mPosition + (place - mPosition) * blend;

    // look at the target, a little above its center
    const Lumen::Math::Vector3 look = targetPosition + Lumen::Math::Vector3(0.f, mLookHeight, 0.f) - mPosition;
    const float across = std::sqrt(look.x * look.x + look.z * look.z);
    if ((across > 0.f) || (look.y != 0.f))
    {
        const float lookYaw = (across > 0.f) ? Lumen::Math::ToDegrees(std::atan2(look.x, look.z)) : mYaw;
        const float lookPitch = -Lumen::Math::ToDegrees(std::atan2(look.y, across));
        transform->SetWorldRotation(Lumen::Math::Quaternion::FromYawPitchRoll(lookYaw, lookPitch, 0.f));
    }
    transform->SetWorldPosition(mPosition);
}
