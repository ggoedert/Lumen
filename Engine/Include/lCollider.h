//==============================================================================================================================================================================
/// \file
/// \brief     collider interface, the shapes of the body of an entity: a box, a sphere and a capsule
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================
#pragma once

#include "lComponent.h"
#include "lMath.h"

/// Lumen namespace
namespace Lumen
{
    CLASS_PTR_DEF(Collider);
    CLASS_WEAK_PTR_DEF(Collider);
    CLASS_PTR_DEF(BoxCollider);
    CLASS_WEAK_PTR_DEF(BoxCollider);
    CLASS_PTR_DEF(SphereCollider);
    CLASS_WEAK_PTR_DEF(SphereCollider);
    CLASS_PTR_DEF(CapsuleCollider);
    CLASS_WEAK_PTR_DEF(CapsuleCollider);

    /// the shape of a collider, in the space of its entity, before the scale of the entity
    struct ColliderShape
    {
        /// the kind of a shape
        enum class Kind { Box, Sphere, Capsule };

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
    };

    /// Collider class, shape of its entity's physics body (static without a Rigidbody), uses entity world scale
    class Collider : public Component
    {
        CLASS_NO_DEFAULT_CTOR(Collider);
        CLASS_NO_COPY_MOVE(Collider);

    public:
        /// whether a component is a collider
        [[nodiscard]] static bool IsCollider(const Lumen::Component &component);

        /// the shape of the collider
        [[nodiscard]] virtual ColliderShape GetShape() const = 0;

        /// the center of the shape, from the origin of the entity
        Property<Math::Vector3> mCenter { *this, "Center", Math::Vector3(0.f, 0.f, 0.f) };

    protected:
        /// constructs a collider
        explicit Collider(HashType type, std::string_view name, const EntityWeakPtr &entity);
    };

    /// BoxCollider class, a box along the axes of its entity
    class BoxCollider : public Collider
    {
        CLASS_NO_DEFAULT_CTOR(BoxCollider);
        CLASS_NO_COPY_MOVE(BoxCollider);
        COMPONENT_TYPEINFO;

    public:
        /// creates a smart pointer version of the box collider component
        static ComponentPtr MakePtr(const EngineWeakPtr &engine, const EntityWeakPtr &entity);

        /// the shape of the collider
        [[nodiscard]] ColliderShape GetShape() const override;

        /// the size of the box, the cube of the Create menu is 1
        Property<Math::Vector3> mSize { *this, "Size", Math::Vector3(1.f, 1.f, 1.f) };

    private:
        /// constructs a box collider
        explicit BoxCollider(const EntityWeakPtr &entity);
    };

    /// SphereCollider class, a sphere
    class SphereCollider : public Collider
    {
        CLASS_NO_DEFAULT_CTOR(SphereCollider);
        CLASS_NO_COPY_MOVE(SphereCollider);
        COMPONENT_TYPEINFO;

    public:
        /// creates a smart pointer version of the sphere collider component
        static ComponentPtr MakePtr(const EngineWeakPtr &engine, const EntityWeakPtr &entity);

        /// the shape of the collider
        [[nodiscard]] ColliderShape GetShape() const override;

        /// the radius of the sphere, the sphere of the Create menu is 0.5
        Property<float> mRadius { *this, "Radius", 0.5f, { .mMin = 0.f, .mMax = 1000.f } };

    private:
        /// constructs a sphere collider
        explicit SphereCollider(const EntityWeakPtr &entity);
    };

    /// CapsuleCollider class, a capsule along the Y axis of its entity, a sphere when its height is not above its diameter
    class CapsuleCollider : public Collider
    {
        CLASS_NO_DEFAULT_CTOR(CapsuleCollider);
        CLASS_NO_COPY_MOVE(CapsuleCollider);
        COMPONENT_TYPEINFO;

    public:
        /// creates a smart pointer version of the capsule collider component
        static ComponentPtr MakePtr(const EngineWeakPtr &engine, const EntityWeakPtr &entity);

        /// the shape of the collider
        [[nodiscard]] ColliderShape GetShape() const override;

        /// the radius of the capsule, the capsule of the Create menu is 0.5
        Property<float> mRadius { *this, "Radius", 0.5f, { .mMin = 0.f, .mMax = 1000.f } };

        /// the height of the capsule from end to end, the capsule of the Create menu is 2
        Property<float> mHeight { *this, "Height", 2.f, { .mMin = 0.f, .mMax = 1000.f } };

    private:
        /// constructs a capsule collider
        explicit CapsuleCollider(const EntityWeakPtr &entity);
    };
}
