//==============================================================================================================================================================================
/// \file
/// \brief     shape, the region of a collider or a volume
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================

#include "lShape.h"

/// \cond
#include <algorithm>
#include <cmath>
#include <limits>
/// \endcond

using namespace Lumen;

/// the shape in the world, placed by a world matrix
PlacedShape Shape::Place(const Math::Matrix44 &world) const
{
    PlacedShape placed;
    placed.mKind = mKind;
    const Math::Vector3 scale(world.Row3(0).Length(), world.Row3(1).Length(), world.Row3(2).Length());
    for (size_t axis = 0; axis < 3; axis++)
    {
        Math::Vector3 direction = world.Row3(axis);
        if (direction.Normalize())
        {
            placed.mAxes[axis] = direction;
        }
    }
    placed.mCenter = world.Row3(3) + placed.mAxes[0] * (mCenter.x * scale.x) + placed.mAxes[1] * (mCenter.y * scale.y) + placed.mAxes[2] * (mCenter.z * scale.z);
    switch (mKind)
    {
    case Kind::Box:
        placed.mHalfSize = Math::Vector3(std::abs(mSize.x * scale.x) * 0.5f, std::abs(mSize.y * scale.y) * 0.5f, std::abs(mSize.z * scale.z) * 0.5f);
        break;

    case Kind::Sphere:
        placed.mRadius = mRadius * (std::max)({ scale.x, scale.y, scale.z });
        break;

    case Kind::Capsule:
        // a capsule whose height is not above its diameter is a sphere
        placed.mRadius = mRadius * (std::max)(scale.x, scale.z);
        placed.mHalfHeight = (std::max)(mHeight * scale.y * 0.5f - placed.mRadius, 0.f);
        break;

    case Kind::Infinite:
        break;
    }
    return placed;
}

/// the distance of a point of the world to the surface of the shape, negative inside
float PlacedShape::SignedDistance(const Math::Vector3 &point) const
{
    // the point in the space of the shape, from its center along its axes
    const Math::Vector3 offset = point - mCenter;
    const Math::Vector3 local(offset.Dot(mAxes[0]), offset.Dot(mAxes[1]), offset.Dot(mAxes[2]));
    switch (mKind)
    {
    case Shape::Kind::Box:
    {
        // outside, the distance to the nearest point of the box; inside, minus the distance to the nearest face
        const Math::Vector3 q(std::abs(local.x) - mHalfSize.x, std::abs(local.y) - mHalfSize.y, std::abs(local.z) - mHalfSize.z);
        const Math::Vector3 outside((std::max)(q.x, 0.f), (std::max)(q.y, 0.f), (std::max)(q.z, 0.f));
        return outside.Length() + (std::min)((std::max)({ q.x, q.y, q.z }), 0.f);
    }

    case Shape::Kind::Sphere:
        return local.Length() - mRadius;

    case Shape::Kind::Capsule:
    {
        // the distance to the segment along the up axis, less the radius
        const Math::Vector3 nearest(local.x, local.y - std::clamp(local.y, -mHalfHeight, mHalfHeight), local.z);
        return nearest.Length() - mRadius;
    }

    case Shape::Kind::Infinite:
        break;
    }
    return -std::numeric_limits<float>::infinity();
}
