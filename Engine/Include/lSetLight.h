//==============================================================================================================================================================================
/// \file
/// \brief     SetLight interface
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================
#pragma once

#include "lMath.h"
#include "lRenderCommand.h"

/// Lumen namespace
namespace Lumen
{
    CLASS_UNIQUE_PTR_DEF(SetLight);

    /// SetLight class, a light of the scene in the frame, posted by every Light component; the lights of a frame light every view
    class SetLight : public RenderCommand
    {
        CLASS_NO_DEFAULT_CTOR(SetLight);
        OBJECT_TYPEINFO;

    public:
        /// kind of a light, the one of its component
        enum class Kind
        {
            Directional, ///< light from far away in one direction
            Point,       ///< light from a point in every direction
            Spot         ///< light from a point in a cone around its direction
        };

        /// construct unique pointer
        static SetLightUniquePtr MakeUniquePtr(Kind kind, const Math::Vector3 &position, const Math::Vector3 &direction, const Math::Vector3 &color, float intensity,
            float range, float innerConeAngle, float outerConeAngle)
        {
            return SetLightUniquePtr(new SetLight(kind, position, direction, color, intensity, range, innerConeAngle, outerConeAngle));
        };

        /// destroys set light
        ~SetLight() override = default;

        /// kind of the light
        Kind mKind;

        /// position in the world, of a point or a spot light
        Math::Vector3 mPosition;

        /// direction the light shines along in the world, of unit length, of a directional or a spot light
        Math::Vector3 mDirection;

        /// color, linear red, green and blue
        Math::Vector3 mColor;

        /// intensity, in lux for a directional light and candela for a point or a spot light
        float mIntensity;

        /// distance the light reaches zero at, zero when it has no range
        float mRange;

        /// angle of the inner cone of a spot light, in degrees from its direction
        float mInnerConeAngle;

        /// angle of the outer cone of a spot light, in degrees from its direction
        float mOuterConeAngle;

    private:
        /// constructor
        explicit SetLight(Kind kind, const Math::Vector3 &position, const Math::Vector3 &direction, const Math::Vector3 &color, float intensity, float range,
            float innerConeAngle, float outerConeAngle) :
            RenderCommand(Type()), mKind(kind), mPosition(position), mDirection(direction), mColor(color), mIntensity(intensity), mRange(range),
            mInnerConeAngle(innerConeAngle), mOuterConeAngle(outerConeAngle) {}
    };
}
