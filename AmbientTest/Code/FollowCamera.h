//==============================================================================================================================================================================
/// \file
/// \brief     follow camera interface, follows an entity from behind and above, smoothed
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================
#pragma once

#include "AmbientTest.h"

#include "lBehavior.h"
#include "lMath.h"

/// FollowCamera smoothly follows a target from behind and above, looking at it; the right stick, Q/E, or right mouse button rotates around the target
class FollowCamera : public Lumen::Behavior
{
    CLASS_NO_DEFAULT_CTOR(FollowCamera);
    CLASS_NO_COPY_MOVE(FollowCamera);
    COMPONENT_TYPEINFO;

public:
    /// start from the direction the camera faces, and jump to its place
    void Start() override;

    /// turn about the target and follow it, once per frame, after the fixed steps moved it
    void Update() override;

private:
    /// constructs a follow camera
    explicit FollowCamera(const Lumen::EntityWeakPtr &entity);

    /// creates a smart pointer version of the follow camera component
    static Lumen::ComponentPtr MakePtr(const Lumen::EngineWeakPtr &engine, const Lumen::EntityWeakPtr &entity);

    /// follow the target, at once or smoothed over a time
    void Follow(float deltaTime, bool snap);

    /// the name of the entity it follows
    Lumen::Property<std::string> mTarget { *this, "Target", std::string("Player") };

    /// how far behind the target it stays, across the ground, in meters
    Lumen::Property<float> mDistance { *this, "Distance", 8.f, { .mMin = 0.f, .mMax = 100.f } };

    /// how far above the target it stays, in meters
    Lumen::Property<float> mHeight { *this, "Height", 4.f, { .mMin = -100.f, .mMax = 100.f } };

    /// how high above the center of the target it looks, in meters
    Lumen::Property<float> mLookHeight { *this, "LookHeight", 0.5f, { .mMin = -10.f, .mMax = 10.f } };

    /// how fast it catches up with its place, more is stiffer, 0 never moves
    Lumen::Property<float> mSmoothing { *this, "Smoothing", 6.f, { .mMin = 0.f, .mMax = 50.f } };

    /// how fast the right stick, or Q and E, turn it about the target, in degrees per second
    Lumen::Property<float> mOrbitSpeed { *this, "OrbitSpeed", 120.f, { .mMin = 0.f, .mMax = 720.f } };

    /// how much the mouse turns it about the target while the right button is held, in degrees per unit of MouseX
    Lumen::Property<float> mMouseOrbit { *this, "MouseOrbit", 3.f, { .mMin = 0.f, .mMax = 30.f } };

    /// the direction it looks at the target from, in degrees about Y, 0 looks along +Z
    float mYaw = 0.f;

    /// its position, smoothed
    Lumen::Math::Vector3 mPosition;
};
