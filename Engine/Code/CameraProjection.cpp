//==============================================================================================================================================================================
/// \file
/// \brief     Camera projection
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================

#include "lCameraProjection.h"

/// \cond
#include <cmath>
/// \endcond

using namespace Lumen;

/// set from the world matrix of a camera, its vertical field of view in degrees, the distance of its near plane and its viewport, false when nothing can be projected
bool CameraProjection::Set(const Math::Matrix44 &world, float fieldOfView, float nearPlane, const Math::Vector2 &origin, const Math::Vector2 &size)
{
    mRight = world.Row3(0);
    mUp = world.Row3(1);
    mForward = world.Row3(2);
    mPosition = world.Row3(3);
    mTanHalfFieldOfView = std::tan(Math::ToRadians(fieldOfView) * 0.5f);
    mOrthographicSize = 0.f;
    mNearPlane = nearPlane;
    mOrigin = origin;
    mSize = size;
    return Math::Matrix33(mRight, mUp, mForward).Inverse(mToCamera) && (mSize.y >= 1.f) && (mTanHalfFieldOfView > 0.f);
}

/// set an orthographic projection from the world matrix of a camera, half the height of its view in the world, the distance of its near plane and its viewport
bool CameraProjection::SetOrthographic(const Math::Matrix44 &world, float size, float nearPlane, const Math::Vector2 &origin, const Math::Vector2 &viewport)
{
    mRight = world.Row3(0);
    mUp = world.Row3(1);
    mForward = world.Row3(2);
    mPosition = world.Row3(3);
    mTanHalfFieldOfView = 0.f;
    mOrthographicSize = size;
    mNearPlane = nearPlane;
    mOrigin = origin;
    mSize = viewport;
    return Math::Matrix33(mRight, mUp, mForward).Inverse(mToCamera) && (mSize.y >= 1.f) && (mOrthographicSize > 0.f);
}

/// position in the space of the camera of a world position, z is its depth
Math::Vector3 CameraProjection::WorldToCamera(const Math::Vector3 &position) const
{
    return (position - mPosition) * mToCamera;
}

/// position on the screen of a world position, false when the position is not in front of the near plane
bool CameraProjection::WorldToScreen(const Math::Vector3 &position, Math::Vector2 &screen) const
{
    const Math::Vector3 local = WorldToCamera(position);
    if (local.z <= mNearPlane)
    {
        return false;
    }
    const float scale = PixelsAtDepth(local.z);
    screen = Math::Vector2(mOrigin.x + mSize.x * 0.5f + local.x * scale, mOrigin.y + mSize.y * 0.5f - local.y * scale);
    return true;
}

/// ray of the camera through a position on the screen, its distance along the ray is the depth
Math::Ray CameraProjection::ScreenRay(const Math::Vector2 &screen) const
{
    const float scale = PixelsPerUnit();
    const float x = (screen.x - mOrigin.x - mSize.x * 0.5f) / scale;
    const float y = (mOrigin.y + mSize.y * 0.5f - screen.y) / scale;
    if (IsOrthographic())
    {
        // parallel rays, from the plane of the camera under the position
        return Math::Ray(mPosition + mRight * x + mUp * y, mForward);
    }
    return Math::Ray(mPosition, mForward + mRight * x + mUp * y);
}

/// pixels of the screen that a length of the world covers at a depth of one, at any depth when orthographic
float CameraProjection::PixelsPerUnit() const
{
    if (IsOrthographic())
    {
        return mSize.y / (2.f * mOrthographicSize);
    }
    return mSize.y / (2.f * mTanHalfFieldOfView);
}

/// length in the world of a pixel of the screen at a depth
float CameraProjection::UnitsPerPixel(float depth) const
{
    return 1.f / PixelsAtDepth(depth);
}

/// length in the world that covers a number of pixels of the screen at the depth of a world position, false when the position is not in front of the near plane
bool CameraProjection::PixelsToWorld(const Math::Vector3 &position, float pixels, float &length) const
{
    const float depth = WorldToCamera(position).z;
    if (depth <= mNearPlane)
    {
        return false;
    }
    length = pixels * UnitsPerPixel(depth) * mUp.Length();
    return true;
}

/// direction on the screen, of unit length, of a world direction at a world position, false when it has no length on the screen
bool CameraProjection::ScreenDirection(const Math::Vector3 &position, const Math::Vector3 &direction, Math::Vector2 &screenDirection) const
{
    // a short step along the direction, a step of the world at the depth of the position
    float step = 0.f;
    Math::Vector2 start;
    Math::Vector2 end;
    if (!PixelsToWorld(position, 1.f, step) || !WorldToScreen(position, start) || !WorldToScreen(position + direction * step, end))
    {
        return false;
    }
    Math::Vector2 delta = end - start;
    if (delta.Length() <= 1e-6f)
    {
        return false;
    }
    delta.Normalize();
    screenDirection = delta;
    return true;
}

/// direction from a world position to the camera, of unit length, backwards along the view at the position of the camera, and everywhere when orthographic
Math::Vector3 CameraProjection::DirectionToCamera(const Math::Vector3 &position) const
{
    Math::Vector3 direction = mPosition - position;
    if (IsOrthographic() || !direction.Normalize())
    {
        direction = -mForward;
        direction.Normalize();
    }
    return direction;
}

/// pixels of the screen that a length of the world covers at a depth
float CameraProjection::PixelsAtDepth(float depth) const
{
    return IsOrthographic() ? PixelsPerUnit() : PixelsPerUnit() / depth;
}
