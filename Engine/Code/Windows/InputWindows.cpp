//==============================================================================================================================================================================
/// \file
/// \brief     input, windows support: the keyboard, the mouse and the gamepads read with DirectXTK
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================

#include "lEngineWindows.h"
#include "lInput.h"

#include "EngineWindows.h"
#include "../InputPlatform.h"

#ifdef EDITOR
#include "lImGuiLib.h"
#endif

/// \cond
#include <GamePad.h>
#include <Keyboard.h>
#include <Mouse.h>
#include <cmath>
#include <iterator>
#include <memory>
/// \endcond

/// Lumen Input Hidden namespace
namespace Lumen::Input::Hidden
{
    /// the input devices of windows
    struct InputWindows
    {
        /// the main window
        HWND mWindow = nullptr;

        /// the devices of DirectXTK, each one is the only one of its kind
        std::unique_ptr<DirectX::Keyboard> mKeyboard;
        std::unique_ptr<DirectX::Mouse> mMouse;
        std::unique_ptr<DirectX::GamePad> mGamePad;

        /// whether the cursor is locked, hidden and kept in a rectangle
        bool mCursorLocked = false;

#ifdef EDITOR
        /// the window procedure of the windows of ImGui, and the function that creates them
        WNDPROC mImGuiWindowProc = nullptr;
        void (*mImGuiCreateWindow)(ImGuiViewport *viewport) = nullptr;
#endif
    };

    /// input devices
    InputWindows gInputWindows;

#ifdef EDITOR
    /// window procedure of the windows of ImGui, a panel taken out of the main window is one: its keys and buttons go to the input too
    LRESULT CALLBACK ImGuiWindowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
    {
        Windows::InputProcessMessage(message, wParam, lParam);
        return CallWindowProcW(gInputWindows.mImGuiWindowProc, window, message, wParam, lParam);
    }

    /// create a window of ImGui, and put the input in front of its procedure
    void CreateImGuiWindow(ImGuiViewport *viewport)
    {
        gInputWindows.mImGuiCreateWindow(viewport);
        if (HWND window = static_cast<HWND>(viewport->PlatformHandleRaw))
        {
            // every window of ImGui has the procedure of its class
            WNDPROC previous = reinterpret_cast<WNDPROC>(SetWindowLongPtrW(window, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(&ImGuiWindowProc)));
            if (previous != &ImGuiWindowProc)
            {
                gInputWindows.mImGuiWindowProc = previous;
            }
        }
    }
#endif
}

/// create the input devices of the main window
void Lumen::Windows::InputInitialize(HWND window)
{
    Input::Hidden::InputWindows &input = Input::Hidden::gInputWindows;
    input.mWindow = window;
    input.mKeyboard = std::make_unique<DirectX::Keyboard>();
    input.mMouse = std::make_unique<DirectX::Mouse>();
    input.mGamePad = std::make_unique<DirectX::GamePad>();
}

/// destroy the input devices, the gamepads stop vibrating and the cursor is released
void Lumen::Windows::InputShutdown()
{
    Input::Hidden::InputWindows &input = Input::Hidden::gInputWindows;
    if (input.mGamePad)
    {
        for (int player = 0; player < Input::cMaxGamepads; player++)
        {
            input.mGamePad->SetVibration(player, 0.f, 0.f);
        }
    }
    if (input.mCursorLocked)
    {
        ClipCursor(nullptr);
        input.mCursorLocked = false;
    }
    input.mGamePad.reset();
    input.mMouse.reset();
    input.mKeyboard.reset();
}

/// give a message of a window to the keyboard and the mouse, they take the ones they need
void Lumen::Windows::InputProcessMessage(UINT message, WPARAM wParam, LPARAM lParam)
{
    if (Input::Hidden::gInputWindows.mKeyboard)
    {
        DirectX::Keyboard::ProcessMessage(message, wParam, lParam);
        DirectX::Mouse::ProcessMessage(message, wParam, lParam);
    }
}

/// whether the cursor is hidden over the main window
bool Lumen::Windows::InputHidesCursor()
{
    return Input::Hidden::gInputWindows.mCursorLocked;
}

#ifdef EDITOR
/// put the input in front of the procedure of the windows ImGui creates, call it after the backend of ImGui is initialized
void Lumen::Windows::InputHookImGuiWindows()
{
    ImGuiPlatformIO &platformIO = ImGui::GetPlatformIO();
    Input::Hidden::gInputWindows.mImGuiCreateWindow = platformIO.Platform_CreateWindow;
    platformIO.Platform_CreateWindow = &Input::Hidden::CreateImGuiWindow;
}
#endif

/// read the state of the devices
void Lumen::Input::Platform::Read(State &state)
{
    const Hidden::InputWindows &input = Hidden::gInputWindows;
    if (!input.mKeyboard)
    {
        return;
    }

    // the application is active when the window in front is one of its own, a panel of the editor taken out of the main window too
    DWORD processId = 0;
    if (HWND foreground = GetForegroundWindow())
    {
        GetWindowThreadProcessId(foreground, &processId);
    }
    state.mActive = processId == GetCurrentProcessId();

    // the keys, the virtual key codes are the values of Key
    const DirectX::Keyboard::State keyboard = input.mKeyboard->GetState();
    for (size_t key = 0; key < 255; key++)
    {
        state.mKeys[key] = keyboard.IsKeyDown(static_cast<DirectX::Keyboard::Keys>(key));
    }

    // the mouse, its position is the one of the cursor on the screen, it is right whatever window is under it
    const DirectX::Mouse::State mouse = input.mMouse->GetState();
    state.mButtons[static_cast<size_t>(MouseButton::Left)] = mouse.leftButton;
    state.mButtons[static_cast<size_t>(MouseButton::Right)] = mouse.rightButton;
    state.mButtons[static_cast<size_t>(MouseButton::Middle)] = mouse.middleButton;
    state.mButtons[static_cast<size_t>(MouseButton::X1)] = mouse.xButton1;
    state.mButtons[static_cast<size_t>(MouseButton::X2)] = mouse.xButton2;
    state.mWheel = static_cast<float>(mouse.scrollWheelValue) / WHEEL_DELTA;
    POINT cursor {};
    if (GetCursorPos(&cursor))
    {
        state.mCursor = Math::Vector2(static_cast<float>(cursor.x), static_cast<float>(cursor.y));
    }

    // the client area of the main window
    RECT client {};
    POINT origin {};
    if (GetClientRect(input.mWindow, &client) && ClientToScreen(input.mWindow, &origin))
    {
        state.mWindowOrigin = Math::Vector2(static_cast<float>(origin.x), static_cast<float>(origin.y));
        state.mWindowSize = Math::Vector2(static_cast<float>(client.right - client.left), static_cast<float>(client.bottom - client.top));
    }

    // the gamepads, with a round dead zone on the sticks
    for (int player = 0; player < cMaxGamepads; player++)
    {
        const DirectX::GamePad::State pad = input.mGamePad->GetState(player, DirectX::GamePad::DEAD_ZONE_CIRCULAR);
        GamepadState &gamepad = state.mGamepads[player];
        gamepad.mConnected = pad.IsConnected();
        if (!gamepad.mConnected)
        {
            continue;
        }
        const bool buttons[] = { pad.buttons.a, pad.buttons.b, pad.buttons.x, pad.buttons.y, pad.buttons.leftStick, pad.buttons.rightStick,
            pad.buttons.leftShoulder, pad.buttons.rightShoulder, pad.buttons.back, pad.buttons.start, pad.dpad.up, pad.dpad.down, pad.dpad.left, pad.dpad.right };
        static_assert(std::size(buttons) == static_cast<size_t>(GamepadButton::Count));
        for (size_t button = 0; button < std::size(buttons); button++)
        {
            gamepad.mButtons[button] = buttons[button];
        }
        gamepad.mLeftStick = Math::Vector2(pad.thumbSticks.leftX, pad.thumbSticks.leftY);
        gamepad.mRightStick = Math::Vector2(pad.thumbSticks.rightX, pad.thumbSticks.rightY);
        gamepad.mLeftTrigger = pad.triggers.left;
        gamepad.mRightTrigger = pad.triggers.right;
    }
}

/// set the vibration of the gamepad of a player
void Lumen::Input::Platform::SetVibration(int player, float low, float high)
{
    if (Hidden::gInputWindows.mGamePad)
    {
        Hidden::gInputWindows.mGamePad->SetVibration(player, low, high);
    }
}

/// lock the cursor in a rectangle of the screen, hidden and put back at its center, or release it
void Lumen::Input::Platform::LockCursor(bool lock, const Math::Vector2 &origin, const Math::Vector2 &size)
{
    Hidden::InputWindows &input = Hidden::gInputWindows;
    if (lock)
    {
        const RECT rect { static_cast<LONG>(origin.x), static_cast<LONG>(origin.y), static_cast<LONG>(origin.x + size.x), static_cast<LONG>(origin.y + size.y) };
        ClipCursor(&rect);
        SetCursorPos(static_cast<int>(std::floor(origin.x + size.x * 0.5f)), static_cast<int>(std::floor(origin.y + size.y * 0.5f)));
        SetCursor(nullptr);
        input.mCursorLocked = true;
    }
    else if (input.mCursorLocked)
    {
        ClipCursor(nullptr);
        SetCursor(LoadCursorW(nullptr, IDC_ARROW));
        input.mCursorLocked = false;
    }
}
