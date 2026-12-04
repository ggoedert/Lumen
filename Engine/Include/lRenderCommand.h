//==============================================================================================================================================================================
/// \file
/// \brief     Render Command interface
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================
#pragma once

#include "lObject.h"

/// Lumen namespace
namespace Lumen
{
    CLASS_UNIQUE_PTR_DEF(RenderCommand);

    /// parts that are drawn of what a command draws over the scene (it hides nothing): the hidden part is the one the scene is in front of, the visible part the rest
    enum class DrawMode { Normal, Hidden, All };

    /// whether a mode draws the visible part
    [[nodiscard]] constexpr bool DrawsVisible(DrawMode mode) { return mode != DrawMode::Hidden; }

    /// whether a mode draws the hidden part
    [[nodiscard]] constexpr bool DrawsHidden(DrawMode mode) { return mode != DrawMode::Normal; }

    /// Render command class
    class RenderCommand : public Object
    {
        CLASS_NO_DEFAULT_CTOR(RenderCommand);
        CLASS_NO_COPY_MOVE(RenderCommand);

    public:
        /// destroys render command
        ~RenderCommand() override = default;

    protected:
        /// constructor
        explicit RenderCommand(HashType type) : Object(type) {}
    };
}
