//==============================================================================================================================================================================
/// \file
/// \brief     Editor Game interface
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================
#pragma once
#ifdef EDITOR

#include "lDefs.h"

/// Lumen namespace
namespace Lumen
{
    CLASS_PTR_DEF(Engine);
    CLASS_PTR_DEF(EditorGame);

    /// EditorGame class, the panel that shows what the game sees: the view of the game, drawn from the camera of the scene
    class EditorGame
    {
        CLASS_NO_COPY_MOVE(EditorGame);

    public:
        /// destructor
        ~EditorGame();

        /// creates a smart pointer version of the editor game
        static EditorGamePtr MakePtr();

        /// editor game dialog name
        static const char *Name();

        /// run editor game
        void Run(Lumen::EnginePtr engine);

        /// return editor game window visibility
        bool Visible();

        /// set editor game window visibility
        void Show(bool visible);

        /// whether the panel is focused and its view is drawn, the game has input in Play then
        [[nodiscard]] bool IsFocused() const;

    protected:
        /// constructs editor game
        explicit EditorGame();

    private:
        /// private implementation
        CLASS_PIMPL_DEF(Impl);
    };
}
#endif
