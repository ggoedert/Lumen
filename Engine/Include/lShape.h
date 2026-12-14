//==============================================================================================================================================================================
/// \file
/// \brief     Shape interface, the region of a collider or a volume
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================
#pragma once

#include "lMath.h"

/// Lumen namespace
namespace Lumen
{
    struct PlacedShape;

    /// Shape struct, a box, a sphere, a capsule or everywhere, in the space of its entity, before the scale of the entity
    struct Shape
    {
        /// the kind of a shape
        enum class Kind { Box, Sphere, Capsule, Infinite };

        /// the kind
        Kind mKind = Kind::Box;

        /// the center, from the origin of the entity
        Math::Vector3 mCenter;

        /// the size of a box
        Math::Vector3 mSize;

        /// the radius of a sphere or a capsule
        float mRadius = 0.f;

        /// the height of a capsule from end to end, along Y
        float mHeight = 0.f;

        /// the shape in the world, placed by a world matrix: each axis scaled by the length of that axis of the matrix, a sphere by the largest, a capsule
        /// across by the largest of X and Z and along by Y
        [[nodiscard]] PlacedShape Place(const Math::Matrix44 &world) const;
    };

    /// PlacedShape struct, a shape in the world, its center, its axes and its sizes in world units
    struct PlacedShape
    {
        /// the kind
        Shape::Kind mKind = Shape::Kind::Box;

        /// the center in the world
        Math::Vector3 mCenter;

        /// the right (X), up (Y) and forward (Z) axes of the shape in the world, of unit length
        Math::Vector3 mAxes[3] = { Math::Vector3(1.f, 0.f, 0.f), Math::Vector3(0.f, 1.f, 0.f), Math::Vector3(0.f, 0.f, 1.f) };

        /// half the size of a box along each of its axes
        Math::Vector3 mHalfSize;

        /// the radius of a sphere or a capsule
        float mRadius = 0.f;

        /// half the length of the cylinder of a capsule, along its up axis, zero for a capsule that is a sphere
        float mHalfHeight = 0.f;

        /// the distance of a point of the world to the surface of the shape, negative inside, minus infinity for everywhere
        [[nodiscard]] float SignedDistance(const Math::Vector3 &point) const;
    };
}
