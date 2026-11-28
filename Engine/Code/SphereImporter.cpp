//==============================================================================================================================================================================
/// \file
/// \brief     sphere importer, the procedural UV sphere, editor only
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================
#ifdef EDITOR

#include "lMeshImporter.h"
#include "lMath.h"

/// \cond
#include <algorithm>
#include <cmath>
/// \endcond

using namespace Lumen;

/// Lumen Hidden namespace
namespace Lumen::Hidden
{
    /// default radius of the sphere
    static constexpr float cSphereRadius = 0.5f;

    /// default count of segments around the vertical axis
    static constexpr int cSphereSegments = 32;

    /// default count of rings from pole to pole
    static constexpr int cSphereRings = 16;

    /// fewest segments, a triangle
    static constexpr int cSphereMinSegments = 3;

    /// fewest rings, two cones
    static constexpr int cSphereMinRings = 2;

    /// float setting of a meta, the fallback when it is missing or not a number
    static float MetaFloat(const Serialized::Type &meta, const char *key, float fallback)
    {
        auto it = meta.find(key);
        return ((it != meta.end()) && it->is_number()) ? it->get<float>() : fallback;
    }

    /// integer setting of a meta, the fallback when it is missing or not an integer
    static int MetaInt(const Serialized::Type &meta, const char *key, int fallback)
    {
        auto it = meta.find(key);
        return ((it != meta.end()) && it->is_number_integer()) ? it->get<int>() : fallback;
    }
}

//==============================================================================================================================================================================

/// generate a UV sphere centered on the origin, the meta has its Radius, its Segments around the vertical axis and its Rings from pole to pole
Expected<Mesh::Data> SphereImporter::Import(const std::filesystem::path &path, const Serialized::Type &meta)
{
    float radius = Hidden::MetaFloat(meta, "Radius", Hidden::cSphereRadius);
    if (!(radius > 0.f))
    {
        radius = Hidden::cSphereRadius;
    }
    const int segments = (std::max)(Hidden::MetaInt(meta, "Segments", Hidden::cSphereSegments), Hidden::cSphereMinSegments);
    const int rings = (std::max)(Hidden::MetaInt(meta, "Rings", Hidden::cSphereRings), Hidden::cSphereMinRings);

    // a grid of (rings + 1) rows of (segments + 1) vertices: the seam column and the pole rows are duplicated so each vertex has its own
    // texture coordinates, u goes around the sphere and v from the top pole (0) to the bottom one (1)
    Mesh::Data data;
    const int columns = segments + 1;
    data.mVertices.reserve(static_cast<size_t>(rings + 1) * columns);
    for (int ring = 0; ring <= rings; ring++)
    {
        const float v = static_cast<float>(ring) / static_cast<float>(rings);
        const float theta = v * Math::PI;
        const float sinTheta = std::sin(theta);
        const float cosTheta = std::cos(theta);
        for (int segment = 0; segment <= segments; segment++)
        {
            const float u = static_cast<float>(segment) / static_cast<float>(segments);
            const float phi = u * 2.f * Math::PI;
            const Math::Vector3 normal(sinTheta * std::sin(phi), cosTheta, sinTheta * std::cos(phi));
            data.mVertices.push_back({ Math::Vector3(normal.x * radius, normal.y * radius, normal.z * radius), normal, Math::Vector2(u, v) });
        }
    }

    // two triangles per cell, clockwise seen from outside in the left handed space, the triangle of a cell that touches a pole has no area
    // and is left out
    data.mIndices.reserve(static_cast<size_t>(rings - 1) * segments * 6);
    for (int ring = 0; ring < rings; ring++)
    {
        for (int segment = 0; segment < segments; segment++)
        {
            const uint32_t topLeft = static_cast<uint32_t>(ring * columns + segment);
            const uint32_t topRight = topLeft + 1;
            const uint32_t bottomLeft = topLeft + static_cast<uint32_t>(columns);
            const uint32_t bottomRight = bottomLeft + 1;
            if (ring > 0)
            {
                data.mIndices.insert(data.mIndices.end(), { topLeft, bottomLeft, topRight });
            }
            if (ring < rings - 1)
            {
                data.mIndices.insert(data.mIndices.end(), { topRight, bottomLeft, bottomRight });
            }
        }
    }
    return data;
}

#endif
