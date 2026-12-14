//==============================================================================================================================================================================
/// \file
/// \brief     ambient volume, a region of the scene with an ambient light of its own
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================

#include "lAmbientVolume.h"
#include "lEntity.h"
#include "lTransform.h"

/// \cond
#include <algorithm>
#include <string_view>
#include <vector>
/// \endcond

using namespace Lumen;

DEFINE_COMPONENT_TYPEINFO(AmbientVolume);

/// constructs a box ambient volume
AmbientVolume::AmbientVolume(const EntityWeakPtr &entity) : Component(Type(), Name(), entity) {}

/// creates a smart pointer version of the ambient volume component
ComponentPtr AmbientVolume::MakePtr(const EngineWeakPtr & /*engine*/, const EntityWeakPtr &entity)
{
    return ComponentPtr(new AmbientVolume(entity));
}

/// the shape of the volume, in the space of its entity
Shape AmbientVolume::GetShape() const
{
    switch (mShape.Get())
    {
    case Kind::Box:
        return Shape { .mKind = Shape::Kind::Box, .mCenter = mCenter, .mSize = mSize };

    case Kind::Sphere:
        return Shape { .mKind = Shape::Kind::Sphere, .mCenter = mCenter, .mRadius = mRadius };

    case Kind::Infinite:
        break;
    }
    return Shape { .mKind = Shape::Kind::Infinite };
}

/// run component, adds the volume of the frame, placed by the world matrix of its entity
void AmbientVolume::Run()
{
    EntityPtr entity = Entity().lock();
    TransformPtr transform = entity ? entity->Transform().lock() : nullptr;
    if (!transform)
    {
        return;
    }
    Math::Matrix44 world;
    transform->GetWorldMatrix(world);
    Ambient::AddVolume(entity, GetShape().Place(world), mColor.Get() * mIntensity.Get(), mBlendDistance);
}

#ifdef EDITOR
/// get the properties the editor shows, the size of a box, the radius of a sphere, neither and no center for everywhere
void AmbientVolume::GetEditorProperties(EditorProperties &properties) const
{
    Component::GetEditorProperties(properties);
    const Kind kind = mShape;
    std::erase_if(properties, [kind](const EditorProperty &property)
    {
        return ((property.mName == "Size") && (kind != Kind::Box)) || ((property.mName == "Radius") && (kind != Kind::Sphere)) ||
            ((property.mName == "Center") && (kind == Kind::Infinite));
    });
}
#endif
