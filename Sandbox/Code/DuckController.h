//==============================================================================================================================================================================
/// \file
/// \brief     duck controller interface, drives the duck over the ground with the keyboard or a gamepad
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================
#pragma once

#include "Sandbox.h"

#include "lBehavior.h"

/// DuckController class, drives its entity like a tank: Vertical drives forward and back, Horizontal turns, Jump jumps when on the ground. Needs a Rigidbody
class DuckController : public Lumen::Behavior
{
    CLASS_NO_DEFAULT_CTOR(DuckController);
    CLASS_NO_COPY_MOVE(DuckController);
    COMPONENT_TYPEINFO;

public:
    /// read the jump button, once per frame
    void Update() override;

    /// drive, turn and jump, at the fixed step
    void FixedUpdate() override;

private:
    /// constructs a duck controller
    explicit DuckController(const Lumen::EntityWeakPtr &entity);

    /// creates a smart pointer version of the duck controller component
    static Lumen::ComponentPtr MakePtr(const Lumen::EngineWeakPtr &engine, const Lumen::EntityWeakPtr &entity);

    /// top speed, in meters per second
    Lumen::Property<float> mSpeed { *this, "Speed", 4.f, { .mMin = 0.f, .mMax = 20.f } };

    /// how fast it reaches the speed it is driven at, and stops, in meters per second squared
    Lumen::Property<float> mAcceleration { *this, "Acceleration", 12.f, { .mMin = 0.f, .mMax = 100.f } };

    /// turn speed, in degrees per second
    Lumen::Property<float> mTurnSpeed { *this, "TurnSpeed", 150.f, { .mMin = 0.f, .mMax = 720.f } };

    /// the upward speed of a jump, in meters per second
    Lumen::Property<float> mJumpSpeed { *this, "JumpSpeed", 5.f, { .mMin = 0.f, .mMax = 20.f } };

    /// the jump button was pressed in a frame, the next fixed step jumps
    bool mJumpPressed = false;
};
