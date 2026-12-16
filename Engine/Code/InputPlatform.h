//==============================================================================================================================================================================
/// \file
/// \brief     input platform interface, what a platform gives to the Input namespace
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================
#pragma once

#include "lInput.h"

/// \cond
#include <array>
#include <bitset>
/// \endcond

/// Lumen Input Platform namespace, what a platform implements for the Input namespace, shared by Input.cpp and the input of each platform
namespace Lumen::Input::Platform
{
    /// the state of a gamepad as the platform reads it
    struct GamepadState
    {
        /// whether it is connected
        bool mConnected = false;

        /// the buttons held
        std::bitset<static_cast<size_t>(GamepadButton::Count)> mButtons;

        /// the sticks, y up, with a dead zone
        Math::Vector2 mLeftStick;
        Math::Vector2 mRightStick;

        /// the triggers
        float mLeftTrigger = 0.f;
        float mRightTrigger = 0.f;
    };

    /// the state of the devices as the platform reads it
    struct State
    {
        /// whether the application has the focus of the system
        bool mActive = false;

        /// the keys held, by virtual key code
        std::bitset<256> mKeys;

        /// the mouse buttons held
        std::bitset<static_cast<size_t>(MouseButton::Count)> mButtons;

        /// the turn of the wheel since the start, in notches
        float mWheel = 0.f;

        /// the cursor in the pixels of the screen
        Math::Vector2 mCursor;

        /// the client area of the main window in the pixels of the screen, the view of a game build
        Math::Vector2 mWindowOrigin;
        Math::Vector2 mWindowSize;

        /// the gamepads
        std::array<GamepadState, cMaxGamepads> mGamepads;
    };

    /// read the state of the devices
    void Read(State &state);

    /// set the vibration of the gamepad of a player
    void SetVibration(int player, float low, float high);

    /// lock the cursor in a rectangle of the screen, hidden and put back at its center rounded down to a pixel, or release it
    void LockCursor(bool lock, const Math::Vector2 &origin, const Math::Vector2 &size);
}
