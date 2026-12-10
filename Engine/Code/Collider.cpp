//==============================================================================================================================================================================
/// \file
/// \brief     collider, the box, sphere and capsule colliders
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================

#include "lCollider.h"

using namespace Lumen;

DEFINE_COMPONENT_TYPEINFO(BoxCollider);
DEFINE_COMPONENT_TYPEINFO(SphereCollider);
DEFINE_COMPONENT_TYPEINFO(CapsuleCollider);

/// constructs a collider
Collider::Collider(HashType type, std::string_view name, const EntityWeakPtr &entity) : Component(type, name, entity) {}

/// whether a component is a collider
bool Collider::IsCollider(const Lumen::Component &component)
{
    const HashType type = component.Type();
    return (type == BoxCollider::Type()) || (type == SphereCollider::Type()) || (type == CapsuleCollider::Type());
}

//==============================================================================================================================================================================

/// constructs a box collider
BoxCollider::BoxCollider(const EntityWeakPtr &entity) : Collider(Type(), Name(), entity) {}

/// creates a smart pointer version of the box collider component
ComponentPtr BoxCollider::MakePtr(const EngineWeakPtr &engine, const EntityWeakPtr &entity)
{
    return ComponentPtr(new BoxCollider(entity));
}

/// the shape of the collider
ColliderShape BoxCollider::GetShape() const
{
    return ColliderShape { .mKind = ColliderShape::Kind::Box, .mCenter = mCenter, .mSize = mSize };
}

//==============================================================================================================================================================================

/// constructs a sphere collider
SphereCollider::SphereCollider(const EntityWeakPtr &entity) : Collider(Type(), Name(), entity) {}

/// creates a smart pointer version of the sphere collider component
ComponentPtr SphereCollider::MakePtr(const EngineWeakPtr &engine, const EntityWeakPtr &entity)
{
    return ComponentPtr(new SphereCollider(entity));
}

/// the shape of the collider
ColliderShape SphereCollider::GetShape() const
{
    return ColliderShape { .mKind = ColliderShape::Kind::Sphere, .mCenter = mCenter, .mRadius = mRadius };
}

//==============================================================================================================================================================================

/// constructs a capsule collider
CapsuleCollider::CapsuleCollider(const EntityWeakPtr &entity) : Collider(Type(), Name(), entity) {}

/// creates a smart pointer version of the capsule collider component
ComponentPtr CapsuleCollider::MakePtr(const EngineWeakPtr &engine, const EntityWeakPtr &entity)
{
    return ComponentPtr(new CapsuleCollider(entity));
}

/// the shape of the collider
ColliderShape CapsuleCollider::GetShape() const
{
    return ColliderShape { .mKind = ColliderShape::Kind::Capsule, .mCenter = mCenter, .mRadius = mRadius, .mHeight = mHeight };
}
