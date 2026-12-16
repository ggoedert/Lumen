//==============================================================================================================================================================================
/// \file
/// \brief     Light
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================

#include "lLight.h"
#include "lTransform.h"
#include "lEngine.h"
#include "lSetLight.h"

/// \cond
#include <array>
#include <format>
#include <stdexcept>
#include <string>
#include <vector>
/// \endcond

using namespace Lumen;

/// Lumen Hidden namespace
namespace Lumen::Hidden
{
    /// type token
    const std::string cTypeToken = std::string("Type");

    /// type token packed
    const Hash cTypeTokenPacked = Serialized::PackToken(cTypeToken);

    /// color token, the color of a light
    const std::string cColorToken = std::string("Color");

    /// color token packed
    const Hash cColorTokenPacked = Serialized::PackToken(cColorToken);

    /// intensity token, the intensity of a light
    const std::string cIntensityToken = std::string("Intensity");

    /// intensity token packed
    const Hash cIntensityTokenPacked = Serialized::PackToken(cIntensityToken);

    /// range token, the range of a light
    const std::string cRangeToken = std::string("Range");

    /// range token packed
    const Hash cRangeTokenPacked = Serialized::PackToken(cRangeToken);

    /// inner cone angle token, the inner cone of a spot light
    const std::string cInnerConeAngleToken = std::string("InnerConeAngle");

    /// inner cone angle token packed
    const Hash cInnerConeAngleTokenPacked = Serialized::PackToken(cInnerConeAngleToken);

    /// outer cone angle token, the outer cone of a spot light
    const std::string cOuterConeAngleToken = std::string("OuterConeAngle");

    /// outer cone angle token packed
    const Hash cOuterConeAngleTokenPacked = Serialized::PackToken(cOuterConeAngleToken);
}

/// Lumen Hidden namespace
namespace Lumen::Hidden
{
    /// names of the kinds of light, as the scene file stores them, the names of glTF
    static constexpr const char *cLightKindNames[static_cast<size_t>(Light::Kind::Count)] = { "Directional", "Point", "Spot" };

    /// white, the default color of a light
    static const Math::Vector3 cLightWhite = Math::Vector3(1.f, 1.f, 1.f);

    /// whether two angles, in degrees, are the cones of a spot light
    static bool AreConeAngles(float innerConeAngle, float outerConeAngle)
    {
        return (innerConeAngle >= 0.f) && (innerConeAngle < outerConeAngle) && (outerConeAngle <= Light::cMaxConeAngle);
    }
}

//==============================================================================================================================================================================

DEFINE_COMPONENT_TYPEINFO(Light);

/// Light::Impl class, the values of the light
class Light::Impl
{
    CLASS_NO_COPY_MOVE(Impl);
    CLASS_PTR_UNIQUEMAKER(Impl);
    friend class Light;

public:
    /// constructs a white point light of intensity 1 with no range
    explicit Impl(const EngineWeakPtr &engine) : mEngine(engine) {}

private:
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

/// constructs a white point light of intensity 1 with no range
Light::Light(const EngineWeakPtr &engine, const EntityWeakPtr &entity) : Component(Type(), Name(), entity), mImpl(Impl::MakeUniquePtr(engine)) {}

/// destroys light
Light::~Light() = default;

/// creates a smart pointer version of the light component
ComponentPtr Light::MakePtr(const EngineWeakPtr &engine, const EntityWeakPtr &entity)
{
    return ComponentPtr(new Light(engine, entity));
}

/// name of a kind of light, as the scene file stores it
const char *Light::KindName(Kind kind)
{
    L_ASSERT(static_cast<size_t>(kind) < static_cast<size_t>(Kind::Count));
    return Hidden::cLightKindNames[static_cast<size_t>(kind)];
}

/// serialize, the kind always, the other values only when they differ from the defaults
void Light::Serialize(Serialized::Type &out, bool packed) const
{
    Serialized::SerializeValue(out, packed, Hidden::cTypeToken, Hidden::cTypeTokenPacked, KindName(mImpl->mKind));
    if (mImpl->mColor != Hidden::cLightWhite)
    {
        Serialized::SerializeValue(out, packed, Hidden::cColorToken, Hidden::cColorTokenPacked, std::array { mImpl->mColor.x, mImpl->mColor.y, mImpl->mColor.z });
    }
    if (mImpl->mIntensity != cDefaultIntensity)
    {
        Serialized::SerializeValue(out, packed, Hidden::cIntensityToken, Hidden::cIntensityTokenPacked, mImpl->mIntensity);
    }
    if (mImpl->mRange != cDefaultRange)
    {
        Serialized::SerializeValue(out, packed, Hidden::cRangeToken, Hidden::cRangeTokenPacked, mImpl->mRange);
    }
    if (mImpl->mInnerConeAngle != cDefaultInnerConeAngle)
    {
        Serialized::SerializeValue(out, packed, Hidden::cInnerConeAngleToken, Hidden::cInnerConeAngleTokenPacked, mImpl->mInnerConeAngle);
    }
    if (mImpl->mOuterConeAngle != cDefaultOuterConeAngle)
    {
        Serialized::SerializeValue(out, packed, Hidden::cOuterConeAngleToken, Hidden::cOuterConeAngleTokenPacked, mImpl->mOuterConeAngle);
    }
}

/// deserialize, a missing value is its default, a light without a kind is a point light
void Light::Deserialize(const Serialized::Type &in, bool packed)
{
    Serialized::Type value;

    Kind kind = Kind::Point;
    if (Serialized::DeserializeValue(in, packed, Hidden::cTypeToken, Hidden::cTypeTokenPacked, value))
    {
        const std::string name = value.is_string() ? value.get<std::string>() : std::string();
        size_t index = 0;
        while ((index < static_cast<size_t>(Kind::Count)) && (name != Hidden::cLightKindNames[index]))
        {
            index++;
        }
        if (index == static_cast<size_t>(Kind::Count))
        {
            throw std::runtime_error(std::format("Unable to read Light::Type, unknown kind of light '{}'", name));
        }
        kind = static_cast<Kind>(index);
    }

    Math::Vector3 color = Hidden::cLightWhite;
    if (Serialized::DeserializeValue(in, packed, Hidden::cColorToken, Hidden::cColorTokenPacked, value))
    {
        if (!value.is_array() || (value.size() != 3) || !value[0].is_number() || !value[1].is_number() || !value[2].is_number())
        {
            throw std::runtime_error(std::format("Unable to read Light::Color"));
        }
        color = Math::Vector3(value[0].get<float>(), value[1].get<float>(), value[2].get<float>());
    }

    // a number that is not given is its default, one that is not a number is bad data
    const auto readFloat = [&](const std::string &token, Hash tokenPacked, float defaultValue)
    {
        if (!Serialized::DeserializeValue(in, packed, token, tokenPacked, value))
        {
            return defaultValue;
        }
        if (!value.is_number())
        {
            throw std::runtime_error(std::format("Unable to read Light::{}", token));
        }
        return value.get<float>();
    };
    const float intensity = readFloat(Hidden::cIntensityToken, Hidden::cIntensityTokenPacked, cDefaultIntensity);
    const float range = readFloat(Hidden::cRangeToken, Hidden::cRangeTokenPacked, cDefaultRange);
    const float innerConeAngle = readFloat(Hidden::cInnerConeAngleToken, Hidden::cInnerConeAngleTokenPacked, cDefaultInnerConeAngle);
    const float outerConeAngle = readFloat(Hidden::cOuterConeAngleToken, Hidden::cOuterConeAngleTokenPacked, cDefaultOuterConeAngle);
    if ((intensity < 0.f) || (range < 0.f))
    {
        throw std::runtime_error(std::format("Unable to read a Light, its intensity and its range can not be negative"));
    }
    if (!Hidden::AreConeAngles(innerConeAngle, outerConeAngle))
    {
        throw std::runtime_error(std::format("Unable to read the cones of a Light, 0 <= InnerConeAngle < OuterConeAngle <= {} is needed", cMaxConeAngle));
    }

    mImpl->mKind = kind;
    mImpl->mColor = color;
    mImpl->mIntensity = intensity;
    mImpl->mRange = range;
    mImpl->mInnerConeAngle = innerConeAngle;
    mImpl->mOuterConeAngle = outerConeAngle;
}

/// get the world matrix of the light, the one of its entity, the identity without one
void Light::GetWorldMatrix(Math::Matrix44 &world) const
{
    world = Math::Matrix44::cIdentity;
    if (auto entity = Entity().lock())
    {
        if (auto transform = entity->Transform().lock())
        {
            transform->GetWorldMatrix(world);
        }
    }
}

/// run component, posts the light of the frame: its position and its +Z axis in the world, the scale of the entity does not change it
void Light::Run()
{
    auto engine = mImpl->mEngine.lock();
    if (!engine)
    {
        return;
    }
    Math::Matrix44 world;
    GetWorldMatrix(world);
    Math::Vector3 direction = world.Row3(2);
    if (!direction.Normalize())
    {
        direction = Math::Vector3(0.f, 0.f, 1.f);
    }
    static_assert((static_cast<int>(Kind::Directional) == static_cast<int>(SetLight::Kind::Directional)) &&
        (static_cast<int>(Kind::Point) == static_cast<int>(SetLight::Kind::Point)) && (static_cast<int>(Kind::Spot) == static_cast<int>(SetLight::Kind::Spot)),
        "the kinds of Light and SetLight must match");
    engine->PostRenderCommand(SetLight::MakeUniquePtr(static_cast<SetLight::Kind>(mImpl->mKind), world.Row3(3), direction, mImpl->mColor, mImpl->mIntensity, mImpl->mRange, mImpl->mInnerConeAngle,
        mImpl->mOuterConeAngle));
}

/// get the kind of the light
Light::Kind Light::GetKind() const
{
    return mImpl->mKind;
}

/// set the kind of the light
void Light::SetKind(Kind kind)
{
    L_ASSERT(static_cast<size_t>(kind) < static_cast<size_t>(Kind::Count));
    mImpl->mKind = kind;
}

/// get the color of the light, linear red, green and blue
const Math::Vector3 &Light::GetColor() const
{
    return mImpl->mColor;
}

/// set the color of the light, linear red, green and blue
void Light::SetColor(const Math::Vector3 &color)
{
    mImpl->mColor = color;
}

/// get the intensity of the light, in candela for a point or a spot light, in lux for a directional light
float Light::GetIntensity() const
{
    return mImpl->mIntensity;
}

/// set the intensity of the light, a negative intensity is zero
void Light::SetIntensity(float intensity)
{
    mImpl->mIntensity = (intensity > 0.f) ? intensity : 0.f;
}

/// get the range of a point or a spot light, the distance the light reaches zero at, zero when it has no range
float Light::GetRange() const
{
    return mImpl->mRange;
}

/// set the range of a point or a spot light, zero or a negative range is no range
void Light::SetRange(float range)
{
    mImpl->mRange = (range > 0.f) ? range : 0.f;
}

/// get the angle of the inner cone of a spot light, in degrees
float Light::GetInnerConeAngle() const
{
    return mImpl->mInnerConeAngle;
}

/// get the angle of the outer cone of a spot light, in degrees
float Light::GetOuterConeAngle() const
{
    return mImpl->mOuterConeAngle;
}

/// set the angles of the cones of a spot light, in degrees, false when they are not cones: 0 <= inner < outer <= 90
bool Light::SetConeAngles(float innerConeAngle, float outerConeAngle)
{
    if (!Hidden::AreConeAngles(innerConeAngle, outerConeAngle))
    {
        return false;
    }
    mImpl->mInnerConeAngle = innerConeAngle;
    mImpl->mOuterConeAngle = outerConeAngle;
    return true;
}

#ifdef EDITOR
/// name of the kind property
static const char *sKindProperty = "Type";

/// name of the color property
static const char *sColorProperty = "Color";

/// name of the intensity property
static const char *sIntensityProperty = "Intensity";

/// name of the range property
static const char *sRangeProperty = "Range";

/// name of the inner cone angle property
static const char *sInnerConeAngleProperty = "Inner Cone Angle";

/// name of the outer cone angle property
static const char *sOuterConeAngleProperty = "Outer Cone Angle";

/// smallest angle the editor leaves between the cones, in degrees
static constexpr float cConeGap = 0.1f;

/// largest intensity and range the editor sets
static constexpr float cEditorMaxValue = 1000000.f;

/// get the properties the editor shows, the range of a point or a spot light and the cones of a spot light
void Light::GetEditorProperties(EditorProperties &properties) const
{
    properties.push_back(EditorProperty::MakeChoice(sKindProperty, static_cast<int>(mImpl->mKind),
        std::vector<std::string>(std::begin(Hidden::cLightKindNames), std::end(Hidden::cLightKindNames))));
    properties.push_back({ sColorProperty, EditorProperty::Type::Color3, mImpl->mColor });
    properties.push_back({ sIntensityProperty, EditorProperty::Type::Float, mImpl->mIntensity, 0.f, cEditorMaxValue });
    if (mImpl->mKind != Kind::Directional)
    {
        properties.push_back({ sRangeProperty, EditorProperty::Type::Float, mImpl->mRange, 0.f, cEditorMaxValue });
    }
    if (mImpl->mKind == Kind::Spot)
    {
        properties.push_back({ sInnerConeAngleProperty, EditorProperty::Type::Float, mImpl->mInnerConeAngle, 0.f, mImpl->mOuterConeAngle - cConeGap });
        properties.push_back({ sOuterConeAngleProperty, EditorProperty::Type::Float, mImpl->mOuterConeAngle, mImpl->mInnerConeAngle + cConeGap, cMaxConeAngle });
    }
}

/// apply a property that was changed in the editor, a value that gives no light is not taken
bool Light::SetEditorProperty(const EditorProperty &property)
{
    if (const int *index = std::get_if<int>(&property.mValue))
    {
        if ((property.mName == sKindProperty) && (*index >= 0) && (*index < static_cast<int>(Kind::Count)))
        {
            mImpl->mKind = static_cast<Kind>(*index);
            return true;
        }
    }
    else if (const Math::Vector3 *color = std::get_if<Math::Vector3>(&property.mValue))
    {
        if (property.mName == sColorProperty)
        {
            mImpl->mColor = *color;
            return true;
        }
    }
    else if (const float *value = std::get_if<float>(&property.mValue))
    {
        if ((property.mName == sIntensityProperty) && (*value >= 0.f))
        {
            mImpl->mIntensity = *value;
            return true;
        }
        if ((property.mName == sRangeProperty) && (*value >= 0.f))
        {
            mImpl->mRange = *value;
            return true;
        }
        if (property.mName == sInnerConeAngleProperty)
        {
            return SetConeAngles(*value, mImpl->mOuterConeAngle);
        }
        if (property.mName == sOuterConeAngleProperty)
        {
            return SetConeAngles(mImpl->mInnerConeAngle, *value);
        }
    }
    return false;
}
#endif
