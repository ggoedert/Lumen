//==============================================================================================================================================================================
/// \file
/// \brief     Ambient interface, the ambient light of the scene, set by its ambient volumes
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================
#pragma once

#include "lDefs.h"
#include "lMath.h"
#include "lShape.h"

/// Lumen namespace
namespace Lumen
{
    CLASS_WEAK_PTR_DEF(Entity);

    /// Ambient namespace: volumes are added each frame and nested by entity hierarchy, each acts only within its nearest ancestor volume
    namespace Ambient
    {
        /// ambient light where no volume reaches, a faint blue
        inline constexpr Math::Vector3 cDefaultColor = Math::Vector3(0.05333332f, 0.09882354f, 0.1819608f);

        /// forget the volumes of the last frame, before the entities run
        void BeginFrame();

        /// add a volume of the frame: its entity, its shape in the world, its color and the distance it fades out over outside its shape
        void AddVolume(const EntityWeakPtr &entity, const PlacedShape &shape, const Math::Vector3 &color, float blendDistance);

        /// ambient light: volume weight is 1 inside, fading to 0 across its blend distance outside, global volumes first, then scene order, children blend over parent color
        [[nodiscard]] Math::Vector3 Sample(const Math::Vector3 &point);
    }
}
