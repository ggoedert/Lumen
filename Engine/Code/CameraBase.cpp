//==============================================================================================================================================================================
/// \file
/// \brief     Camera base
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================

#include "lCameraBase.h"
#include "lCameraProjection.h"
#include "lEngine.h"
#include "lSetCamera.h"

using namespace Lumen;

/// Lumen Hidden namespace
namespace Lumen::Hidden
{
    /// background color token
    const std::string cBackgroundColorToken = std::string("BackgroundColor");

    /// background color token packed
    const Hash cBackgroundColorTokenPacked = Serialized::PackToken(cBackgroundColorToken);

    /// field of view token
    const std::string cFieldOfViewToken = std::string("FieldOfView");

    /// field of view token packed
    const Hash cFieldOfViewTokenPacked = Serialized::PackToken(cFieldOfViewToken);

    /// near plane token
    const std::string cNearPlaneToken = std::string("NearPlane");

    /// near plane token packed
    const Hash cNearPlaneTokenPacked = Serialized::PackToken(cNearPlaneToken);

    /// far plane token
    const std::string cFarPlaneToken = std::string("FarPlane");

    /// far plane token packed
    const Hash cFarPlaneTokenPacked = Serialized::PackToken(cFarPlaneToken);
}

/// post the camera of a render view
void CameraBase::Post(Engine &engine, Id::Type viewId) const
{
    Math::Matrix44 world;
    GetWorldMatrix(world);
    engine.PostRenderCommand(SetCamera::MakeUniquePtr(viewId, world, mFieldOfView, mNearPlane, mFarPlane, mBackgroundColor,
        mOrthographic ? mOrthographicSize : 0.f));
}

/// get the projection of the camera on a viewport of the screen, its top left corner and its size in pixels, false when nothing can be projected
bool CameraBase::GetProjection(const Math::Vector2 &origin, const Math::Vector2 &size, CameraProjection &projection) const
{
    Math::Matrix44 world;
    GetWorldMatrix(world);
    if (mOrthographic)
    {
        return projection.SetOrthographic(world, mOrthographicSize, mNearPlane, origin, size);
    }
    return projection.Set(world, mFieldOfView, mNearPlane, origin, size);
}

/// get background color
const Math::Vector4 &CameraBase::GetBackgroundColor() const
{
    return mBackgroundColor;
}

/// set background color
void CameraBase::SetBackgroundColor(const Math::Vector4 &backgroundColor)
{
    mBackgroundColor = backgroundColor;
}

/// get the vertical field of view, in degrees
float CameraBase::GetFieldOfView() const
{
    return mFieldOfView;
}

/// set the vertical field of view, in degrees
void CameraBase::SetFieldOfView(float fieldOfView)
{
    mFieldOfView = fieldOfView;
}

/// get the distance of the near plane
float CameraBase::GetNearPlane() const
{
    return mNearPlane;
}

/// get the distance of the far plane
float CameraBase::GetFarPlane() const
{
    return mFarPlane;
}

/// set the distances of the near and far planes
void CameraBase::SetPlanes(float nearPlane, float farPlane)
{
    mNearPlane = nearPlane;
    mFarPlane = farPlane;
}

/// whether the projection is orthographic
bool CameraBase::IsOrthographic() const
{
    return mOrthographic;
}

/// set whether the projection is orthographic
void CameraBase::SetOrthographic(bool orthographic)
{
    mOrthographic = orthographic;
}

/// get the size of an orthographic projection
float CameraBase::GetOrthographicSize() const
{
    return mOrthographicSize;
}

/// set the size of an orthographic projection
void CameraBase::SetOrthographicSize(float size)
{
    mOrthographicSize = size;
}

/// serialize the background color and the projection
void CameraBase::SerializeCamera(Serialized::Type &out, bool packed) const
{
    // set background color
    if (mBackgroundColor != Math::Vector4::cZero)
    {
        Serialized::SerializeValue(out, packed, Hidden::cBackgroundColorToken, Hidden::cBackgroundColorTokenPacked,
            std::array { mBackgroundColor.x, mBackgroundColor.y, mBackgroundColor.z, mBackgroundColor.w });
    }

    // set the projection, only what differs from the defaults
    if (mFieldOfView != cDefaultFieldOfView)
    {
        Serialized::SerializeValue(out, packed, Hidden::cFieldOfViewToken, Hidden::cFieldOfViewTokenPacked, mFieldOfView);
    }
    if (mNearPlane != cDefaultNearPlane)
    {
        Serialized::SerializeValue(out, packed, Hidden::cNearPlaneToken, Hidden::cNearPlaneTokenPacked, mNearPlane);
    }
    if (mFarPlane != cDefaultFarPlane)
    {
        Serialized::SerializeValue(out, packed, Hidden::cFarPlaneToken, Hidden::cFarPlaneTokenPacked, mFarPlane);
    }
}

/// deserialize the background color and the projection
void CameraBase::DeserializeCamera(const Serialized::Type &in, bool packed)
{
    Serialized::Type value;

    // get background color
    mBackgroundColor = Math::Vector4::cZero;
    if (Serialized::DeserializeValue(in, packed, Hidden::cBackgroundColorToken, Hidden::cBackgroundColorTokenPacked, value))
    {
        if (value.size() != 4)
        {
            throw std::runtime_error(std::format("Unable to read Camera::BackgroundColor"));
        }
        mBackgroundColor = Math::Vector4 { value.get<std::vector<float>>().data() };
    }

    // get the projection
    float fieldOfView = cDefaultFieldOfView;
    float nearPlane = cDefaultNearPlane;
    float farPlane = cDefaultFarPlane;
    if (Serialized::DeserializeValue(in, packed, Hidden::cFieldOfViewToken, Hidden::cFieldOfViewTokenPacked, value) && value.is_number())
    {
        fieldOfView = value.get<float>();
    }
    if (Serialized::DeserializeValue(in, packed, Hidden::cNearPlaneToken, Hidden::cNearPlaneTokenPacked, value) && value.is_number())
    {
        nearPlane = value.get<float>();
    }
    if (Serialized::DeserializeValue(in, packed, Hidden::cFarPlaneToken, Hidden::cFarPlaneTokenPacked, value) && value.is_number())
    {
        farPlane = value.get<float>();
    }
    if ((fieldOfView <= 0.f) || (fieldOfView >= 180.f) || (nearPlane <= 0.f) || (farPlane <= nearPlane))
    {
        throw std::runtime_error(std::format("Unable to read the projection of a Camera"));
    }
    mFieldOfView = fieldOfView;
    mNearPlane = nearPlane;
    mFarPlane = farPlane;
}

#ifdef EDITOR
/// name of the background color property
static const char *sBackgroundColorProperty = "Background Color";

/// name of the field of view property
static const char *sFieldOfViewProperty = "Field of View";

/// name of the near plane property
static const char *sNearPlaneProperty = "Near Plane";

/// name of the far plane property
static const char *sFarPlaneProperty = "Far Plane";

/// smallest distance the editor leaves between the planes, and before the near one
static constexpr float cPlaneGap = 0.001f;

/// get the properties the editor shows, the planes limit each other
void CameraBase::GetCameraProperties(EditorProperties &properties) const
{
    properties.push_back({ sBackgroundColorProperty, EditorProperty::Type::Color, mBackgroundColor });
    properties.push_back({ sFieldOfViewProperty, EditorProperty::Type::Float, mFieldOfView, 1.f, 179.f });
    properties.push_back({ sNearPlaneProperty, EditorProperty::Type::Float, mNearPlane, cPlaneGap, mFarPlane - cPlaneGap });
    properties.push_back({ sFarPlaneProperty, EditorProperty::Type::Float, mFarPlane, mNearPlane + cPlaneGap, 1000000.f });
}

/// apply a property that was changed in the editor, a value that gives no projection is not taken
bool CameraBase::SetCameraProperty(const EditorProperty &property)
{
    if (const Math::Vector4 *color = std::get_if<Math::Vector4>(&property.mValue))
    {
        if (property.mName == sBackgroundColorProperty)
        {
            mBackgroundColor = *color;
            return true;
        }
    }
    else if (const float *value = std::get_if<float>(&property.mValue))
    {
        if ((property.mName == sFieldOfViewProperty) && (*value > 0.f) && (*value < 180.f))
        {
            mFieldOfView = *value;
            return true;
        }
        if ((property.mName == sNearPlaneProperty) && (*value > 0.f) && (*value < mFarPlane))
        {
            mNearPlane = *value;
            return true;
        }
        if ((property.mName == sFarPlaneProperty) && (*value > mNearPlane))
        {
            mFarPlane = *value;
            return true;
        }
    }
    return false;
}
#endif
