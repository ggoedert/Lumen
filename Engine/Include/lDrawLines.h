//==============================================================================================================================================================================
/// \file
/// \brief     DrawLines interface
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================
#pragma once

#include "lId.h"
#include "lMath.h"
#include "lRenderCommand.h"

/// \cond
#include <vector>
/// \endcond

/// Lumen namespace
namespace Lumen
{
    CLASS_UNIQUE_PTR_DEF(DrawLines);

    /// DrawLines class, lines drawn in one render view after the primitives, a line hides nothing: the part of a line the scene is in front of
    /// is its hidden part, the rest its visible part, and the mode says which parts are drawn
    class DrawLines : public RenderCommand
    {
        CLASS_NO_DEFAULT_CTOR(DrawLines);
        OBJECT_TYPEINFO;

    public:
        /// parts of the lines that are drawn
        enum class Mode
        {
            /// the visible part, with the color
            Normal,

            /// the hidden part, with the hidden color
            Hidden,

            /// both parts, each with its color, the whole line when the colors are the same
            All
        };

        /// construct unique pointer, of lines drawn in the normal mode, only their visible part
        static DrawLinesUniquePtr MakeUniquePtr(Id::Type viewId, std::vector<Math::Vector3> &&points, const Math::Vector4 &color)
        {
            return DrawLinesUniquePtr(new DrawLines(viewId, std::move(points), Mode::Normal, color, color));
        };

        /// construct unique pointer, of lines drawn in a mode, with the color of their visible part and the one of their hidden part
        static DrawLinesUniquePtr MakeUniquePtr(Id::Type viewId, std::vector<Math::Vector3> &&points, Mode mode, const Math::Vector4 &color,
            const Math::Vector4 &hiddenColor)
        {
            return DrawLinesUniquePtr(new DrawLines(viewId, std::move(points), mode, color, hiddenColor));
        };

        /// destroys draw lines
        ~DrawLines() override = default;

        /// whether the visible part of the lines is drawn
        [[nodiscard]] bool DrawsVisible() const { return mMode != Mode::Hidden; }

        /// whether the hidden part of the lines is drawn
        [[nodiscard]] bool DrawsHidden() const { return mMode != Mode::Normal; }

        /// render view the lines are drawn in, Engine::cGameView is the view of the game
        Id::Type mViewId;

        /// ends of the lines, in the world, two for each line
        std::vector<Math::Vector3> mPoints;

        /// parts of the lines that are drawn
        Mode mMode;

        /// color of the visible part of the lines, its alpha blends them with what is drawn under them, opaque with an alpha of one
        Math::Vector4 mColor;

        /// color of the hidden part of the lines, blended by its alpha in the same way
        Math::Vector4 mHiddenColor;

    private:
        /// constructor
        explicit DrawLines(Id::Type viewId, std::vector<Math::Vector3> &&points, Mode mode, const Math::Vector4 &color, const Math::Vector4 &hiddenColor) :
            RenderCommand(Type()), mViewId(viewId), mPoints(std::move(points)), mMode(mode), mColor(color), mHiddenColor(hiddenColor) {}
    };
}
