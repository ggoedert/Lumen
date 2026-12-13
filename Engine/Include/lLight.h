//==============================================================================================================================================================================
/// \file
/// \brief     Light interface
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================
#pragma once

#include "lComponent.h"
#include "lMath.h"

/// Lumen namespace
namespace Lumen
{
    CLASS_PTR_DEF(Light);
    CLASS_WEAK_PTR_DEF(Light);

    /// Light class, a scene light component at its entity, shining along the entity +Z axis: directional, point or spot
    class Light : public Component
    {
        CLASS_NO_DEFAULT_CTOR(Light);
        CLASS_NO_COPY_MOVE(Light);
        COMPONENT_TYPEINFO;

    public:
        /// kind of a light
        enum class Kind
        {
            Directional, ///< light from far away in one direction, like the sun, its intensity is in lux (lm/m2), it has no range and no cone
            Point,       ///< light from a point in every direction, its intensity is in candela (lm/sr)
            Spot,        ///< light from a point in a cone around its direction, its intensity is in candela (lm/sr)
            Count        ///< number of kinds
        };

        /// default intensity, in candela or lux
        static constexpr float cDefaultIntensity = 1.f;

        /// default range, zero is no range: the light reaches any distance, falling off with the inverse square of the distance
        static constexpr float cDefaultRange = 0.f;

        /// default angle of the inner cone of a spot light, in degrees from its direction, the light is full inside it
        static constexpr float cDefaultInnerConeAngle = 0.f;

        /// default angle of the outer cone of a spot light, in degrees from its direction, the light fades out from the inner cone to it
        static constexpr float cDefaultOuterConeAngle = 45.f;

        /// widest angle of the outer cone, in degrees, the cone of a spot light is at most a half space
        static constexpr float cMaxConeAngle = 90.f;

        /// serialize
        void Serialize(Serialized::Type &out, bool packed) const override;

        /// deserialize
        void Deserialize(const Serialized::Type &in, bool packed) override;

        /// get the world matrix of the light, the one of its entity, the light shines along its +Z axis
        void GetWorldMatrix(Math::Matrix44 &world) const;

        /// get the kind of the light
        [[nodiscard]] Kind GetKind() const;

        /// set the kind of the light
        void SetKind(Kind kind);

        /// get the color of the light, linear red, green and blue
        [[nodiscard]] const Math::Vector3 &GetColor() const;

        /// set the color of the light, linear red, green and blue
        void SetColor(const Math::Vector3 &color);

        /// get the intensity of the light, in candela for a point or a spot light, in lux for a directional light
        [[nodiscard]] float GetIntensity() const;

        /// set the intensity of the light, a negative intensity is zero
        void SetIntensity(float intensity);

        /// get the range of a point or a spot light, the distance the light reaches zero at, zero when it has no range
        [[nodiscard]] float GetRange() const;

        /// set the range of a point or a spot light, zero or a negative range is no range
        void SetRange(float range);

        /// get the angle of the inner cone of a spot light, in degrees
        [[nodiscard]] float GetInnerConeAngle() const;

        /// get the angle of the outer cone of a spot light, in degrees
        [[nodiscard]] float GetOuterConeAngle() const;

        /// set the angles of the cones of a spot light, in degrees, false when they are not cones: 0 <= inner < outer <= 90
        bool SetConeAngles(float innerConeAngle, float outerConeAngle);

        /// name of a kind of light, as the scene file stores it
        [[nodiscard]] static const char *KindName(Kind kind);

#ifdef EDITOR
        /// get the properties the editor shows, the range of a point or a spot light and the cones of a spot light
        void GetEditorProperties(EditorProperties &properties) const override;

        /// apply a property that was changed in the editor
        bool SetEditorProperty(const EditorProperty &property) override;
#endif

    private:
        /// run component, posts the light of the frame
        void Run() override;

        /// constructs a white point light of intensity 1 with no range
        explicit Light(const EngineWeakPtr &engine, const EntityWeakPtr &entity);

        /// creates a smart pointer version of the light component
        static ComponentPtr MakePtr(const EngineWeakPtr &engine, const EntityWeakPtr &entity);

        /// kind of the light
        Kind mKind = Kind::Point;

        /// color of the light, linear red, green and blue
        Math::Vector3 mColor = Math::Vector3(1.f, 1.f, 1.f);

        /// intensity, in candela or lux
        float mIntensity = cDefaultIntensity;

        /// range, zero is no range
        float mRange = cDefaultRange;

        /// angle of the inner cone, in degrees
        float mInnerConeAngle = cDefaultInnerConeAngle;

        /// angle of the outer cone, in degrees
        float mOuterConeAngle = cDefaultOuterConeAngle;

        /// engine the light is posted to
        EngineWeakPtr mEngine;
    };
}
