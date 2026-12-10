//==============================================================================================================================================================================
/// \file
/// \brief     Engine windows implementation
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================
#pragma once

#include "EnginePlatform.h"

/// Lumen Windows namespace
namespace Lumen::Windows
{
    /// Engine windows class
    class EngineWindows : public EnginePlatform
    {
        CLASS_NO_COPY_MOVE(EngineWindows);

    public:
        /// simple windows events
        static Lumen::HashType DisplayChanged;
        static Lumen::HashType WindowMoved;
        static Lumen::HashType Suspending;
        static Lumen::HashType Resuming;
        static Lumen::HashType Activated;
        static Lumen::HashType Deactivated;

        /// window size changed event
        CLASS_UNIQUE_PTR_DEF(WindowSizeChanged);
        class WindowSizeChanged : public Event
        {
            OBJECT_TYPEINFO;
        public:
            static EventUniquePtr MakeUniquePtr(int width, int height) { return EventUniquePtr(new WindowSizeChanged(width, height)); }
            int mWidth;
            int mHeight;
        private:
            explicit WindowSizeChanged(int width, int height) : Event(Type()), mWidth(width), mHeight(height) {}
        };

    protected:
        /// constructs an engine
        explicit EngineWindows();

        /// destroys engine
        ~EngineWindows() override;

        /// set configuration
        bool Config(const Object &config) override;

        /// get window handle
        HWND GetWindow();

        /// initialization and management
        bool Initialize() override;

#ifdef EDITOR
        /// get executable name
        std::string GetExecutableName() const override;

        /// get settings
        Engine::Settings GetSettings() noexcept override;

        /// set settings
        void SetSettings(Engine::Settings &settings) noexcept override;

        /// check if light theme is used
        bool IsLightTheme() const override;
#endif

    private:
        /// private implementation
        CLASS_PIMPL_DEF(Impl);
    };

    /// create the input devices of the main window
    void InputInitialize(HWND window);

    /// destroy the input devices, the gamepads stop vibrating and the cursor is released
    void InputShutdown();

    /// give a message of a window to the keyboard and the mouse, they take the ones they need
    void InputProcessMessage(UINT message, WPARAM wParam, LPARAM lParam);

    /// whether the cursor is hidden over the main window
    [[nodiscard]] bool InputHidesCursor();

#ifdef EDITOR
    /// put the input in front of the procedure of the windows ImGui creates, call it after the backend of ImGui is initialized
    void InputHookImGuiWindows();
#endif
}
