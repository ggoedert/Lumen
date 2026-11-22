//==============================================================================================================================================================================
/// \file
/// \brief     DrawSprites interface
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
    CLASS_UNIQUE_PTR_DEF(DrawSprites);

    /// DrawSprites class, rectangles of a texture drawn in one render view after the primitives and the lines, a sprite hides nothing: each
    /// sprite is flat, facing the view at the depth of its position, with a size in pixels, and the mode says which of its parts are drawn,
    /// the part the scene is in front of or the rest
    class DrawSprites : public RenderCommand
    {
        CLASS_NO_DEFAULT_CTOR(DrawSprites);
        OBJECT_TYPEINFO;

    public:
        /// sprite, a rectangle of the texture drawn at a position of the world
        struct Sprite
        {
            /// position in the world the sprite is drawn at, its depth is the depth of the sprite
            Math::Vector3 mPosition;

            /// corners of the sprite in pixels, from the position on the view, y down
            Math::Vector2 mMin;
            Math::Vector2 mMax;

            /// corners of the rectangle of the texture, u and v of the top left corner, then of the bottom right one
            Math::Vector4 mUV;

            /// color the texture is multiplied by in the visible part, its alpha blends the sprite with what is drawn under it
            Math::Vector4 mColor;

            /// color the texture is multiplied by in the hidden part
            Math::Vector4 mHiddenColor;
        };

        /// construct unique pointer
        static DrawSpritesUniquePtr MakeUniquePtr(Id::Type viewId, qword texture, Math::Int2 textureSize, DrawMode mode, std::vector<Sprite> &&sprites)
        {
            return DrawSpritesUniquePtr(new DrawSprites(viewId, texture, textureSize, mode, std::move(sprites)));
        };

        /// destroys draw sprites
        ~DrawSprites() override = default;

        /// render view the sprites are drawn in, Engine::cGameView is the view of the game
        Id::Type mViewId;

        /// texture of the sprites, the handle of the platform the UI shows it with (a descriptor of the GPU on DX12)
        qword mTexture;

        /// size of the texture, in pixels
        Math::Int2 mTextureSize;

        /// parts of the sprites that are drawn
        DrawMode mMode;

        /// sprites, drawn in order
        std::vector<Sprite> mSprites;

    private:
        /// constructor
        explicit DrawSprites(Id::Type viewId, qword texture, Math::Int2 textureSize, DrawMode mode, std::vector<Sprite> &&sprites) :
            RenderCommand(Type()), mViewId(viewId), mTexture(texture), mTextureSize(textureSize), mMode(mode), mSprites(std::move(sprites)) {}
    };
}
