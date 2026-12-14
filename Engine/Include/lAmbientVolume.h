//==============================================================================================================================================================================
/// \file
/// \brief     AmbientVolume interface, a region of the scene with an ambient light of its own
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================
#pragma once

#include "lAmbient.h"
#include "lComponent.h"
#include "lMath.h"
#include "lProperty.h"
#include "lShape.h"

/// Lumen namespace
namespace Lumen
{
    CLASS_PTR_DEF(AmbientVolume);
    CLASS_WEAK_PTR_DEF(AmbientVolume);

    /// AmbientVolume class, the ambient light of a region of the scene, placed and scaled by its entity like a collider; volumes nest by the hierarchy
    /// of their entities: a volume takes effect only inside the volume of its nearest ancestor that has one, and an object takes the ambient of the
    /// deepest volume that holds the center of its mesh, blended at the edges
    class AmbientVolume : public Component
    {
        CLASS_NO_DEFAULT_CTOR(AmbientVolume);
        CLASS_NO_COPY_MOVE(AmbientVolume);
        COMPONENT_TYPEINFO;

    public:
        /// the shape of a volume
        enum class Kind { Infinite, Box, Sphere };

        /// creates a smart pointer version of the ambient volume component
        static ComponentPtr MakePtr(const EngineWeakPtr &engine, const EntityWeakPtr &entity);

        /// the shape of the volume, in the space of its entity
        [[nodiscard]] Shape GetShape() const;

#ifdef EDITOR
        /// get the properties the editor shows, the size of a box, the radius of a sphere, neither and no center for everywhere
        void GetEditorProperties(EditorProperties &properties) const override;
#endif

        /// the shape: everywhere (inside the volume of its parent), a box or a sphere
        Property<Kind> mShape { *this, "Shape", Kind::Box, { .mChoices = { "Infinite", "Box", "Sphere" } } };

        /// the center of the shape, from the origin of the entity
        Property<Math::Vector3> mCenter { *this, "Center", Math::Vector3(0.f, 0.f, 0.f) };

        /// the size of a box, along the axes of the entity
        Property<Math::Vector3> mSize { *this, "Size", Math::Vector3(10.f, 10.f, 10.f) };

        /// the radius of a sphere
        Property<float> mRadius { *this, "Radius", 5.f, { .mMin = 0.f, .mMax = 1000.f } };

        /// the ambient color, linear red, green and blue
        Property<Math::Vector3> mColor { *this, "Color", Ambient::cDefaultColor, { .mColor = true } };

        /// the intensity the color is multiplied by
        Property<float> mIntensity { *this, "Intensity", 1.f, { .mMin = 0.f, .mMax = 8.f } };

        /// the distance outside the shape the volume fades out over
        Property<float> mBlendDistance { *this, "BlendDistance", 1.f, { .mMin = 0.f, .mMax = 100.f } };

    private:
        /// run component, adds the volume of the frame
        void Run() override;

        /// constructs a box ambient volume
        explicit AmbientVolume(const EntityWeakPtr &entity);
    };
}
