//==============================================================================================================================================================================
/// \file
/// \brief     ambient, the ambient light of the scene, set by its ambient volumes
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================

#include "lAmbient.h"
#include "lEntity.h"

/// \cond
#include <algorithm>
#include <unordered_map>
#include <vector>
/// \endcond

using namespace Lumen;

/// Lumen Hidden namespace
namespace Lumen::Hidden
{
    /// a volume of the frame
    struct AmbientVolumeEntry
    {
        /// the entity of the volume
        EntityWeakPtr mEntity;

        /// the shape in the world
        PlacedShape mShape;

        /// the color, linear red, green and blue
        Math::Vector3 mColor;

        /// the distance the volume fades out over, outside its shape
        float mBlendDistance = 0.f;

        /// the volumes nested in this one, by the indices of the volumes
        std::vector<size_t> mChildren;
    };

    /// the volumes of the frame and their hierarchy
    struct AmbientState
    {
        /// the volumes, in the order they were added
        std::vector<AmbientVolumeEntry> mVolumes;

        /// the volumes nested in no other, by their indices
        std::vector<size_t> mRoots;

        /// whether the hierarchy was built from the volumes of this frame
        bool mBuilt = false;
    };

    /// the ambient state
    AmbientState gAmbientState;

    /// how much a volume reaches a point: 1 inside its shape, falling to 0 at its blend distance outside it
    static float AmbientWeight(const AmbientVolumeEntry &volume, const Math::Vector3 &point)
    {
        const float distance = volume.mShape.SignedDistance(point);
        if (distance <= 0.f)
        {
            return 1.f;
        }
        if (volume.mBlendDistance <= 0.f)
        {
            return 0.f;
        }
        return (std::max)(1.f - distance / volume.mBlendDistance, 0.f);
    }

    /// build the hierarchy of the volumes: a volume is nested in the first volume of the nearest ancestor of its entity that has one, the volumes of one
    /// entity are siblings
    static void BuildAmbientHierarchy()
    {
        AmbientState &state = gAmbientState;
        state.mRoots.clear();
        std::unordered_map<const Entity *, size_t> firstVolumes;
        for (size_t index = 0; index < state.mVolumes.size(); index++)
        {
            state.mVolumes[index].mChildren.clear();
            if (EntityPtr entity = state.mVolumes[index].mEntity.lock())
            {
                firstVolumes.emplace(entity.get(), index);
            }
        }
        for (size_t index = 0; index < state.mVolumes.size(); index++)
        {
            std::vector<size_t> *siblings = &state.mRoots;
            EntityPtr entity = state.mVolumes[index].mEntity.lock();
            for (EntityPtr ancestor = entity ? entity->GetParent().lock() : nullptr; ancestor; ancestor = ancestor->GetParent().lock())
            {
                if (auto found = firstVolumes.find(ancestor.get()); found != firstVolumes.end())
                {
                    siblings = &state.mVolumes[found->second].mChildren;
                    break;
                }
            }
            siblings->push_back(index);
        }
        state.mBuilt = true;
    }

    /// the ambient light at a point from the volumes of a level over a base: the volumes everywhere first, then the others in their order, each blending
    /// in by how much it reaches the point the color of its own children over its color, so a later volume wins where two reach the point fully, and
    /// the children of a volume that does not reach the point are never tested
    static Math::Vector3 SampleAmbientLevel(const std::vector<size_t> &level, const Math::Vector3 &point, Math::Vector3 ambient)
    {
        for (const bool everywhere : { true, false })
        {
            for (size_t index : level)
            {
                const AmbientVolumeEntry &volume = gAmbientState.mVolumes[index];
                if ((volume.mShape.mKind == Shape::Kind::Infinite) != everywhere)
                {
                    continue;
                }
                const float weight = AmbientWeight(volume, point);
                if (weight > 0.f)
                {
                    const Math::Vector3 inner = SampleAmbientLevel(volume.mChildren, point, volume.mColor);
                    ambient = ambient + (inner - ambient) * weight;
                }
            }
        }
        return ambient;
    }
}

//==============================================================================================================================================================================

/// forget the volumes of the last frame
void Ambient::BeginFrame()
{
    Hidden::gAmbientState.mVolumes.clear();
    Hidden::gAmbientState.mRoots.clear();
    Hidden::gAmbientState.mBuilt = false;
}

/// add a volume of the frame
void Ambient::AddVolume(const EntityWeakPtr &entity, const PlacedShape &shape, const Math::Vector3 &color, float blendDistance)
{
    Hidden::gAmbientState.mVolumes.push_back(Hidden::AmbientVolumeEntry { .mEntity = entity, .mShape = shape, .mColor = color, .mBlendDistance = blendDistance });
    Hidden::gAmbientState.mBuilt = false;
}

/// the ambient light at a point of the world
Math::Vector3 Ambient::Sample(const Math::Vector3 &point)
{
    Hidden::AmbientState &state = Hidden::gAmbientState;
    if (!state.mBuilt)
    {
        Hidden::BuildAmbientHierarchy();
    }

    return Hidden::SampleAmbientLevel(state.mRoots, point, cDefaultColor);
}
