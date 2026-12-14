//==============================================================================================================================================================================
/// \file
/// \brief     player controller interface, rolls the ball of the player with the keyboard or a gamepad
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================
#pragma once

#include "AmbientTest.h"

#include "lBehavior.h"
#include "lMath.h"

/// PlayerController rolls with camera-relative force, jumps on Jump when grounded, rumbles on hard hits, resets the ball after falling; needs Rigidbody and SphereCollider
class PlayerController : public Lumen::Behavior
{
    CLASS_NO_DEFAULT_CTOR(PlayerController);
    CLASS_NO_COPY_MOVE(PlayerController);
    COMPONENT_TYPEINFO;

public:
    /// remember where the ball starts
    void Start() override;

    /// read the jump button, and stop the rumble when its time is over, once per frame
    void Update() override;

    /// push, jump and respawn, at the fixed step
    void FixedUpdate() override;

    /// rumble the gamepad when the ball hits something hard
    void OnCollisionEnter(const Lumen::Physics::Collision &collision) override;

    /// stop the rumble
    void OnDestroy() override;

private:
    /// constructs a player controller
    explicit PlayerController(const Lumen::EntityWeakPtr &entity);

    /// creates a smart pointer version of the player controller component
    static Lumen::ComponentPtr MakePtr(const Lumen::EngineWeakPtr &engine, const Lumen::EntityWeakPtr &entity);

    /// whether a ray down from the center of the ball finds the ground just under it
    [[nodiscard]] bool IsGrounded(const Lumen::EntityPtr &entity) const;

    /// the force that pushes the ball, in newtons
    Lumen::Property<float> mForce { *this, "Force", 15.f, { .mMin = 0.f, .mMax = 200.f } };

    /// the ball is pushed only while it rolls slower than this along the push, in meters per second
    Lumen::Property<float> mMaxSpeed { *this, "MaxSpeed", 9.f, { .mMin = 0.f, .mMax = 50.f } };

    /// the upward speed of a jump, in meters per second
    Lumen::Property<float> mJumpSpeed { *this, "JumpSpeed", 6.f, { .mMin = 0.f, .mMax = 20.f } };

    /// the name of the entity whose facing turns the input: up on the stick rolls away from it
    Lumen::Property<std::string> mCamera { *this, "Camera", std::string("Camera") };

    /// below this height the ball is put back where it started
    Lumen::Property<float> mRespawnHeight { *this, "RespawnHeight", -10.f, { .mMin = -1000.f, .mMax = 0.f } };

    /// the speed of an impact, along its normal, that rumbles the gamepad at full strength, in meters per second; slower ones rumble less, 0 never rumbles
    Lumen::Property<float> mRumbleImpact { *this, "RumbleImpact", 8.f, { .mMin = 0.f, .mMax = 50.f } };

    /// where the ball started, in the world
    Lumen::Math::Vector3 mStartPosition;

    /// the jump button was pressed in a frame, the next fixed step jumps
    bool mJumpPressed = false;

    /// how long the gamepad still rumbles, in seconds
    float mRumbleTime = 0.f;
};
