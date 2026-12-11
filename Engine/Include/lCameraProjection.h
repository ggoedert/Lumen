//==============================================================================================================================================================================
/// \file
/// \brief     Camera projection interface
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================
#pragma once

#include "lDefs.h"
#include "lMath.h"

/// Lumen namespace
namespace Lumen
{
    /// CameraProjection class, how a camera projects the world on a viewport of the screen
    class CameraProjection
    {
    public:
        /// constructs a projection that projects nothing until it is set
        CameraProjection() = default;

        /// set from the world matrix of a camera, its vertical field of view in degrees, the distance of its near plane and its viewport, false when nothing can be projected
        bool Set(const Math::Matrix44 &world, float fieldOfView, float nearPlane, const Math::Vector2 &origin, const Math::Vector2 &size);

        /// set an orthographic projection from the world matrix of a camera, half the height of its view in the world, the distance of its near plane and its viewport, false when nothing can be projected
        bool SetOrthographic(const Math::Matrix44 &world, float size, float nearPlane, const Math::Vector2 &origin, const Math::Vector2 &viewport);

        /// whether the projection is orthographic, its rays are parallel and a length covers the same pixels at every depth
        [[nodiscard]] bool IsOrthographic() const { return mOrthographicSize > 0.f; }

        /// position in the space of the camera of a world position, z is its depth
        [[nodiscard]] Math::Vector3 WorldToCamera(const Math::Vector3 &position) const;

        /// position on the screen of a world position, false when the position is not in front of the near plane
        bool WorldToScreen(const Math::Vector3 &position, Math::Vector2 &screen) const;

        /// ray of the camera through a position on the screen, from the position of the camera, or from its plane when orthographic, its distance along the ray is the depth
        [[nodiscard]] Math::Ray ScreenRay(const Math::Vector2 &screen) const;

        /// pixels of the screen that a length of the world covers at a depth of one, at any depth when orthographic
        [[nodiscard]] float PixelsPerUnit() const;

        /// length in the world of a pixel of the screen at a depth
        [[nodiscard]] float UnitsPerPixel(float depth) const;

        /// length in the world that covers a number of pixels of the screen at the depth of a world position, false when the position is not in front of the near plane
        bool PixelsToWorld(const Math::Vector3 &position, float pixels, float &length) const;

        /// direction on the screen, of unit length, of a world direction at a world position, false when it has no length on the screen
        bool ScreenDirection(const Math::Vector3 &position, const Math::Vector3 &direction, Math::Vector2 &screenDirection) const;

        /// direction from a world position to the camera, of unit length, backwards along the view at the position of the camera, and everywhere when orthographic
        [[nodiscard]] Math::Vector3 DirectionToCamera(const Math::Vector3 &position) const;

        /// axes of the camera in the world, the rows of its world matrix: right, up and forward, the direction of the view
        [[nodiscard]] const Math::Vector3 &GetRight() const { return mRight; }
        [[nodiscard]] const Math::Vector3 &GetUp() const { return mUp; }
        [[nodiscard]] const Math::Vector3 &GetForward() const { return mForward; }

        /// position of the camera in the world
        [[nodiscard]] const Math::Vector3 &GetPosition() const { return mPosition; }

        /// distance of the near plane
        [[nodiscard]] float GetNearPlane() const { return mNearPlane; }

        /// top left corner of the viewport on the screen
        [[nodiscard]] const Math::Vector2 &GetOrigin() const { return mOrigin; }

        /// size of the viewport, in pixels
        [[nodiscard]] const Math::Vector2 &GetSize() const { return mSize; }

    private:
        /// pixels of the screen that a length of the world covers at a depth
        [[nodiscard]] float PixelsAtDepth(float depth) const;

        /// axes of the camera in the world
        Math::Vector3 mRight;
        Math::Vector3 mUp;
        Math::Vector3 mForward;

        /// position of the camera in the world
        Math::Vector3 mPosition;

        /// inverse of the axes of the camera, from an offset in the world to one in the space of the camera
        Math::Matrix33 mToCamera;

        /// tangent of half the vertical field of view
        float mTanHalfFieldOfView = 0.f;

        /// half the height of the view in the world when orthographic, 0 when the projection is a perspective
        float mOrthographicSize = 0.f;

        /// distance of the near plane
        float mNearPlane = 0.f;

        /// top left corner of the viewport on the screen
        Math::Vector2 mOrigin;

        /// size of the viewport, in pixels
        Math::Vector2 mSize;
    };
}
