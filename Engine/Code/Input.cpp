//==============================================================================================================================================================================
/// \file
/// \brief     input, the keyboard, the mouse and the gamepads as the game sees them
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================

#include "lInput.h"

#include "InputPlatform.h"

/// \cond
#include <algorithm>
#include <cmath>
#include <iterator>
/// \endcond

using namespace Lumen;

/// Lumen Input Hidden namespace
namespace Lumen::Input::Hidden
{
    /// what holds a button: a key, a mouse button and a gamepad button, any of them
    struct InputButton
    {
        Input::Key mKey;
        Input::MouseButton mMouseButton;
        Input::GamepadButton mGamepadButton;
    };

    /// what holds each button, in the order of Input::Button
    constexpr InputButton cInputButtons[] = {
        { Input::Key::Space, Input::MouseButton::Count, Input::GamepadButton::A },          // Jump
        { Input::Key::LeftControl, Input::MouseButton::Left, Input::GamepadButton::X },     // Fire
    };
    static_assert(std::size(cInputButtons) == static_cast<size_t>(Input::Button::Count));

    /// a tenth of a pixel of the mouse is a unit of the axes MouseX and MouseY, as in Unity
    constexpr float cMouseAxisScale = 0.1f;

    /// the state of the input
    struct InputState
    {
        /// the state of the devices this frame and the last one, empty while the game has no input
        Input::Hidden::PlatformState mCurrent;
        Input::Hidden::PlatformState mPrevious;

        /// whether the game has input this frame
        bool mHasInput = false;

#ifdef EDITOR
        /// whether the editor lets the game have input
        bool mEnabled = false;

        /// the view of the game in the pixels of the screen, the image of the Game panel
        Math::Vector2 mViewOrigin;
        Math::Vector2 mViewSize;
#endif

        /// the mouse in the view, its move and the turn of the wheel this frame
        Math::Vector2 mMousePosition;
        Math::Vector2 mMouseDelta;
        float mMouseWheel = 0.f;

        /// the cursor and the wheel of the last frame, to measure their move
        Math::Vector2 mLastCursor;
        float mLastWheel = 0.f;

        /// whether the game asked for the cursor to be locked, and whether it is locked now
        bool mLockRequested = false;
        bool mLockActive = false;

        /// the vibration the game asked for and the one the gamepads have, low and high, per player
        std::array<Math::Vector2, Input::cMaxGamepads> mVibration;
        std::array<Math::Vector2, Input::cMaxGamepads> mVibrationApplied;
    };

    /// input state
    InputState gInput;

    /// whether a player is one of the gamepads
    bool IsPlayer(int player)
    {
        return (player >= 0) && (player < Input::cMaxGamepads);
    }

    /// whether a button is held in a state of the devices
    bool IsInputButtonDown(const Input::Hidden::PlatformState &state, const InputButton &button)
    {
        if (state.mKeys[static_cast<size_t>(button.mKey)])
        {
            return true;
        }
        if ((button.mMouseButton != Input::MouseButton::Count) && state.mButtons[static_cast<size_t>(button.mMouseButton)])
        {
            return true;
        }
        return std::any_of(state.mGamepads.begin(), state.mGamepads.end(),
            [&](const Input::Hidden::GamepadState &gamepad) { return gamepad.mButtons[static_cast<size_t>(button.mGamepadButton)]; });
    }

    /// what holds a button, nullptr for a value that is no button
    const InputButton *FindInputButton(Input::Button button)
    {
        return (button < Input::Button::Count) ? &cInputButtons[static_cast<size_t>(button)] : nullptr;
    }

    /// whether a key is held in a state of the devices
    bool IsKeyDownIn(const Input::Hidden::PlatformState &state, Input::Key key)
    {
        return state.mKeys[static_cast<size_t>(key)];
    }

    /// the value of two opposite keys, -1, 0 or 1
    float KeyAxis(Input::Key negative, Input::Key negative2, Input::Key positive, Input::Key positive2)
    {
        const Input::Hidden::PlatformState &state = gInput.mCurrent;
        float value = 0.f;
        if (IsKeyDownIn(state, negative) || IsKeyDownIn(state, negative2))
        {
            value -= 1.f;
        }
        if (IsKeyDownIn(state, positive) || IsKeyDownIn(state, positive2))
        {
            value += 1.f;
        }
        return value;
    }

    /// apply the vibration the gamepads must have: what the game asked for while it has input, none otherwise
    void ApplyVibration()
    {
        for (int player = 0; player < Input::cMaxGamepads; player++)
        {
            Math::Vector2 vibration = gInput.mHasInput ? gInput.mVibration[player] : Math::Vector2();
            if (!(vibration == gInput.mVibrationApplied[player]))
            {
                gInput.mVibrationApplied[player] = vibration;
                Input::Hidden::PlatformSetVibration(player, vibration.x, vibration.y);
            }
        }
    }
}

/// whether the game has input now
bool Input::HasInput()
{
    return Hidden::gInput.mHasInput;
}

/// whether a key is held
bool Input::IsKeyDown(Key key)
{
    return Hidden::gInput.mCurrent.mKeys[static_cast<size_t>(key)];
}

/// whether a key went down since the last frame
bool Input::WasKeyPressed(Key key)
{
    return Hidden::gInput.mCurrent.mKeys[static_cast<size_t>(key)] && !Hidden::gInput.mPrevious.mKeys[static_cast<size_t>(key)];
}

/// whether a key went up since the last frame
bool Input::WasKeyReleased(Key key)
{
    return !Hidden::gInput.mCurrent.mKeys[static_cast<size_t>(key)] && Hidden::gInput.mPrevious.mKeys[static_cast<size_t>(key)];
}

/// whether a mouse button is held
bool Input::IsMouseButtonDown(MouseButton button)
{
    return (button < MouseButton::Count) && Hidden::gInput.mCurrent.mButtons[static_cast<size_t>(button)];
}

/// whether a mouse button went down since the last frame
bool Input::WasMouseButtonPressed(MouseButton button)
{
    return (button < MouseButton::Count) && Hidden::gInput.mCurrent.mButtons[static_cast<size_t>(button)] &&
        !Hidden::gInput.mPrevious.mButtons[static_cast<size_t>(button)];
}

/// whether a mouse button went up since the last frame
bool Input::WasMouseButtonReleased(MouseButton button)
{
    return (button < MouseButton::Count) && !Hidden::gInput.mCurrent.mButtons[static_cast<size_t>(button)] &&
        Hidden::gInput.mPrevious.mButtons[static_cast<size_t>(button)];
}

/// the position of the mouse in the pixels of the view of the game
Math::Vector2 Input::MousePosition()
{
    return Hidden::gInput.mMousePosition;
}

/// how far the mouse moved since the last frame
Math::Vector2 Input::MouseDelta()
{
    return Hidden::gInput.mMouseDelta;
}

/// how far the wheel turned since the last frame
float Input::MouseWheel()
{
    return Hidden::gInput.mMouseWheel;
}

/// lock the cursor
void Input::SetCursorLocked(bool locked)
{
    Hidden::gInput.mLockRequested = locked;
}

/// whether the game asked for the cursor to be locked
bool Input::IsCursorLocked()
{
    return Hidden::gInput.mLockRequested;
}

/// whether the cursor is locked now
bool Input::IsCursorLockActive()
{
    return Hidden::gInput.mLockActive;
}

/// whether the gamepad of a player is connected
bool Input::IsGamepadConnected(int player)
{
    return Hidden::IsPlayer(player) && Hidden::gInput.mCurrent.mGamepads[player].mConnected;
}

/// whether a button of the gamepad of a player is held
bool Input::IsGamepadButtonDown(GamepadButton button, int player)
{
    return Hidden::IsPlayer(player) && (button < GamepadButton::Count) && Hidden::gInput.mCurrent.mGamepads[player].mButtons[static_cast<size_t>(button)];
}

/// whether a button of the gamepad of a player went down since the last frame
bool Input::WasGamepadButtonPressed(GamepadButton button, int player)
{
    return IsGamepadButtonDown(button, player) && !Hidden::gInput.mPrevious.mGamepads[player].mButtons[static_cast<size_t>(button)];
}

/// whether a button of the gamepad of a player went up since the last frame
bool Input::WasGamepadButtonReleased(GamepadButton button, int player)
{
    return Hidden::IsPlayer(player) && (button < GamepadButton::Count) && !Hidden::gInput.mCurrent.mGamepads[player].mButtons[static_cast<size_t>(button)] &&
        Hidden::gInput.mPrevious.mGamepads[player].mButtons[static_cast<size_t>(button)];
}

/// the left stick of the gamepad of a player
Math::Vector2 Input::GamepadLeftStick(int player)
{
    return Hidden::IsPlayer(player) ? Hidden::gInput.mCurrent.mGamepads[player].mLeftStick : Math::Vector2();
}

/// the right stick of the gamepad of a player
Math::Vector2 Input::GamepadRightStick(int player)
{
    return Hidden::IsPlayer(player) ? Hidden::gInput.mCurrent.mGamepads[player].mRightStick : Math::Vector2();
}

/// the left trigger of the gamepad of a player
float Input::GamepadLeftTrigger(int player)
{
    return Hidden::IsPlayer(player) ? Hidden::gInput.mCurrent.mGamepads[player].mLeftTrigger : 0.f;
}

/// the right trigger of the gamepad of a player
float Input::GamepadRightTrigger(int player)
{
    return Hidden::IsPlayer(player) ? Hidden::gInput.mCurrent.mGamepads[player].mRightTrigger : 0.f;
}

/// make the gamepad of a player vibrate
void Input::SetGamepadVibration(int player, float low, float high)
{
    if (Hidden::IsPlayer(player))
    {
        Hidden::gInput.mVibration[player] = Math::Vector2(std::clamp(low, 0.f, 1.f), std::clamp(high, 0.f, 1.f));
        Hidden::ApplyVibration();
    }
}

/// the value of an axis
float Input::GetAxis(Axis axis)
{
    switch (axis)
    {
    case Axis::Horizontal:
    case Axis::Vertical:
    {
        const bool horizontal = axis == Axis::Horizontal;
        float value = horizontal ? Hidden::KeyAxis(Key::A, Key::Left, Key::D, Key::Right) : Hidden::KeyAxis(Key::S, Key::Down, Key::W, Key::Up);
        for (const Hidden::GamepadState &gamepad : Hidden::gInput.mCurrent.mGamepads)
        {
            value += horizontal ? gamepad.mLeftStick.x : gamepad.mLeftStick.y;
        }
        return std::clamp(value, -1.f, 1.f);
    }
    case Axis::MouseX:
        return Hidden::gInput.mMouseDelta.x * Hidden::cMouseAxisScale;
    case Axis::MouseY:
        return -Hidden::gInput.mMouseDelta.y * Hidden::cMouseAxisScale;
    default:
        return 0.f;
    }
}

/// whether a button is held
bool Input::GetButton(Button button)
{
    const Hidden::InputButton *binding = Hidden::FindInputButton(button);
    return binding && Hidden::IsInputButtonDown(Hidden::gInput.mCurrent, *binding);
}

/// whether a button went down since the last frame
bool Input::GetButtonDown(Button button)
{
    const Hidden::InputButton *binding = Hidden::FindInputButton(button);
    return binding && Hidden::IsInputButtonDown(Hidden::gInput.mCurrent, *binding) && !Hidden::IsInputButtonDown(Hidden::gInput.mPrevious, *binding);
}

/// whether a button went up since the last frame
bool Input::GetButtonUp(Button button)
{
    const Hidden::InputButton *binding = Hidden::FindInputButton(button);
    return binding && !Hidden::IsInputButtonDown(Hidden::gInput.mCurrent, *binding) && Hidden::IsInputButtonDown(Hidden::gInput.mPrevious, *binding);
}

/// read the state of this frame
void Input::Update()
{
    Hidden::InputState &input = Hidden::gInput;

    Hidden::PlatformState state;
    Hidden::PlatformRead(state);

    // the view of the game: the image of the Game panel in the editor, the client area of the window in a game build
#ifdef EDITOR
    const bool enabled = input.mEnabled;
    const Math::Vector2 origin = input.mViewOrigin;
    const Math::Vector2 size = input.mViewSize;
#else
    const bool enabled = true;
    const Math::Vector2 origin = state.mWindowOrigin;
    const Math::Vector2 size = state.mWindowSize;
#endif

    // without input nothing is held and nothing moves, the gamepads stay connected
    const bool hasInput = enabled && state.mActive;
    if (!hasInput)
    {
        state.mKeys.reset();
        state.mButtons.reset();
        for (Hidden::GamepadState &gamepad : state.mGamepads)
        {
            gamepad = Hidden::GamepadState { .mConnected = gamepad.mConnected };
        }
    }

    // on the frame the game gets input, what is already held was not pressed now: the click that focuses the Game panel is no press of the game
    const bool gained = hasInput && !input.mHasInput;
    input.mPrevious = gained ? state : input.mCurrent;
    input.mCurrent = state;
    input.mHasInput = hasInput;

    // the mouse: a locked cursor is put back at the center of the view every frame, and its move is how far it went from there
    const bool measure = hasInput && !gained;
    const bool lock = hasInput && input.mLockRequested;
    const Math::Vector2 center(std::floor(origin.x + size.x * 0.5f), std::floor(origin.y + size.y * 0.5f));
    if (lock)
    {
        input.mMouseDelta = (measure && input.mLockActive) ? state.mCursor - center : Math::Vector2();
        Hidden::PlatformLockCursor(true, origin, size);
        input.mLastCursor = center;
    }
    else
    {
        if (input.mLockActive)
        {
            Hidden::PlatformLockCursor(false, origin, size);
        }
        input.mMouseDelta = measure ? state.mCursor - input.mLastCursor : Math::Vector2();
        input.mLastCursor = state.mCursor;
    }
    input.mLockActive = lock;
    input.mMousePosition = input.mLastCursor - origin;
    input.mMouseWheel = measure ? state.mWheel - input.mLastWheel : 0.f;
    input.mLastWheel = state.mWheel;

    Hidden::ApplyVibration();
}

/// forget what the game asked for
void Input::Reset()
{
    Hidden::gInput.mLockRequested = false;
    Hidden::gInput.mVibration.fill(Math::Vector2());
    Hidden::ApplyVibration();
}

#ifdef EDITOR
/// let the game have input or not
void Input::SetEnabled(bool enabled)
{
    Hidden::gInput.mEnabled = enabled;
}

/// the view of the game in the pixels of the screen
void Input::SetView(const Math::Vector2 &origin, const Math::Vector2 &size)
{
    Hidden::gInput.mViewOrigin = origin;
    Hidden::gInput.mViewSize = size;
}
#endif
