//==============================================================================================================================================================================
/// \file
/// \brief     input interface, the keyboard, the mouse and the gamepads as the game sees them
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================
#pragma once

#include "lDefs.h"
#include "lMath.h"

/// Lumen namespace
namespace Lumen
{
    /// Input namespace, the state of the keyboard, the mouse and the gamepads, read once per frame before the game runs; in the editor the game has input only
    /// while it plays and the Game panel is focused, otherwise no key or button is held and nothing moves
    namespace Input
    {
        /// a key of the keyboard, its value is the virtual key code of Windows
        enum class Key : byte
        {
            None = 0,
            Backspace = 0x08, Tab = 0x09, Enter = 0x0d, Pause = 0x13, CapsLock = 0x14, Escape = 0x1b, Space = 0x20,
            PageUp = 0x21, PageDown = 0x22, End = 0x23, Home = 0x24, Left = 0x25, Up = 0x26, Right = 0x27, Down = 0x28, Insert = 0x2d, Delete = 0x2e,
            D0 = 0x30, D1, D2, D3, D4, D5, D6, D7, D8, D9,
            A = 0x41, B, C, D, E, F, G, H, I, J, K, L, M, N, O, P, Q, R, S, T, U, V, W, X, Y, Z,
            NumPad0 = 0x60, NumPad1, NumPad2, NumPad3, NumPad4, NumPad5, NumPad6, NumPad7, NumPad8, NumPad9,
            Multiply = 0x6a, Add = 0x6b, Subtract = 0x6d, Decimal = 0x6e, Divide = 0x6f,
            F1 = 0x70, F2, F3, F4, F5, F6, F7, F8, F9, F10, F11, F12,
            LeftShift = 0xa0, RightShift = 0xa1, LeftControl = 0xa2, RightControl = 0xa3, LeftAlt = 0xa4, RightAlt = 0xa5,
            Semicolon = 0xba, Plus = 0xbb, Comma = 0xbc, Minus = 0xbd, Period = 0xbe, Slash = 0xbf, Tilde = 0xc0,
            OpenBracket = 0xdb, Backslash = 0xdc, CloseBracket = 0xdd, Quote = 0xde
        };

        /// a button of the mouse
        enum class MouseButton : byte { Left, Right, Middle, X1, X2, Count };

        /// a button of a gamepad, named after the Xbox controller
        enum class GamepadButton : byte
        {
            A, B, X, Y, LeftStick, RightStick, LeftShoulder, RightShoulder, Back, Start, DPadUp, DPadDown, DPadLeft, DPadRight, Count
        };

        /// an axis made of several devices, like Unity's Input Manager, from -1 to 1, not smoothed:
        /// Horizontal (A and D, the left and right arrows, the left stick of any gamepad), Vertical (S and W, the down and up arrows, the left stick, up is positive),
        /// MouseX and MouseY (the move of the mouse, a tenth of its pixels, up is positive, not limited to 1)
        enum class Axis : byte { Horizontal, Vertical, MouseX, MouseY, Count };

        /// a button made of several devices, any of them holds it: Jump (Space, A of any gamepad), Fire (the left mouse button, Left Control, X of any gamepad)
        enum class Button : byte { Jump, Fire, Count };

        /// the number of gamepads, the players 0 to 3
        inline constexpr int cMaxGamepads = 4;

        /// whether the game has input now: in the editor while it plays and the Game panel is focused, in a game build while its window is active
        [[nodiscard]] bool HasInput();

        /// whether a key is held
        [[nodiscard]] bool IsKeyDown(Key key);

        /// whether a key went down since the last frame
        [[nodiscard]] bool WasKeyPressed(Key key);

        /// whether a key went up since the last frame
        [[nodiscard]] bool WasKeyReleased(Key key);

        /// whether a mouse button is held
        [[nodiscard]] bool IsMouseButtonDown(MouseButton button);

        /// whether a mouse button went down since the last frame
        [[nodiscard]] bool WasMouseButtonPressed(MouseButton button);

        /// whether a mouse button went up since the last frame
        [[nodiscard]] bool WasMouseButtonReleased(MouseButton button);

        /// the position of the mouse in the pixels of the view of the game, from its top left corner, y down; it can be outside of the view
        [[nodiscard]] Math::Vector2 MousePosition();

        /// how far the mouse moved since the last frame, in pixels, y down; it keeps moving while the cursor is locked
        [[nodiscard]] Math::Vector2 MouseDelta();

        /// how far the wheel turned since the last frame, in notches, positive away from the user
        [[nodiscard]] float MouseWheel();

        /// lock the cursor: it is hidden and kept in the view of the game, MouseDelta still moves; it is unlocked while the game has no input, and when the editor stops it
        void SetCursorLocked(bool locked);

        /// whether the game asked for the cursor to be locked
        [[nodiscard]] bool IsCursorLocked();

        /// whether the cursor is locked now: the game asked for it and has input
        [[nodiscard]] bool IsCursorLockActive();

        /// whether the gamepad of a player is connected
        [[nodiscard]] bool IsGamepadConnected(int player = 0);

        /// whether a button of the gamepad of a player is held
        [[nodiscard]] bool IsGamepadButtonDown(GamepadButton button, int player = 0);

        /// whether a button of the gamepad of a player went down since the last frame
        [[nodiscard]] bool WasGamepadButtonPressed(GamepadButton button, int player = 0);

        /// whether a button of the gamepad of a player went up since the last frame
        [[nodiscard]] bool WasGamepadButtonReleased(GamepadButton button, int player = 0);

        /// the left stick of the gamepad of a player, each axis from -1 to 1, y up, with a round dead zone
        [[nodiscard]] Math::Vector2 GamepadLeftStick(int player = 0);

        /// the right stick of the gamepad of a player, each axis from -1 to 1, y up, with a round dead zone
        [[nodiscard]] Math::Vector2 GamepadRightStick(int player = 0);

        /// the left trigger of the gamepad of a player, from 0 to 1
        [[nodiscard]] float GamepadLeftTrigger(int player = 0);

        /// the right trigger of the gamepad of a player, from 0 to 1
        [[nodiscard]] float GamepadRightTrigger(int player = 0);

        /// make the gamepad of a player vibrate, the low and the high frequency motors from 0 to 1; it stops while the game has no input, and when the editor stops it
        void SetGamepadVibration(int player, float low, float high);

        /// the value of an axis
        [[nodiscard]] float GetAxis(Axis axis);

        /// whether a button is held
        [[nodiscard]] bool GetButton(Button button);

        /// whether a button went down since the last frame
        [[nodiscard]] bool GetButtonDown(Button button);

        /// whether a button went up since the last frame
        [[nodiscard]] bool GetButtonUp(Button button);

        /// read the state of this frame, the engine calls it before the game runs
        void Update();

        /// forget what the game asked for, the cursor lock and the vibration, the editor calls it when the game stops
        void Reset();

#ifdef EDITOR
        /// let the game have input or not, the editor sets it every frame: while it plays and the Game panel is focused
        void SetEnabled(bool enabled);

        /// the view of the game in the pixels of the screen, its top left corner and its size, the editor sets it every frame to the image of the Game panel
        void SetView(const Math::Vector2 &origin, const Math::Vector2 &size);
#endif
    }
}
