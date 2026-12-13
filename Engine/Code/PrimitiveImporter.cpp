//==============================================================================================================================================================================
/// \file
/// \brief     primitive importers, the procedural cube, plane and capsule, editor only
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
    /// default length of an edge of the cube
    static constexpr float cCubeSize = 1.f;

    /// default length of a side of the plane
    static constexpr float cPlaneSize = 10.f;

    /// default count of cells along a side of the plane
    static constexpr int cPlaneSubdivisions = 10;

    /// most cells along a side of the plane
    static constexpr int cPlaneMaxSubdivisions = 1000;

    /// default radius of the capsule
    static constexpr float cCapsuleRadius = 0.5f;

    /// default height of the capsule, from the top of a cap to the bottom of the other
    static constexpr float cCapsuleHeight = 2.f;

    /// default count of segments around the vertical axis of the capsule
    static constexpr int cCapsuleSegments = 32;

    /// default count of rings of each cap of the capsule, from its pole to the cylinder
    static constexpr int cCapsuleCapRings = 8;

    /// a positive setting, or its default
    static float PositiveSetting(const Serialized::Type &settings, const char *name, float fallback)
    {
        const float value = Importer::SettingFloat(settings, name, fallback);
        return (value > 0.f) ? value : fallback;
    }

    /// add a flat grid of cells facing a normal, centered on a point: the texture goes along u = v x normal to the right and v down, so the face shows it
    /// unmirrored from the side the normal points to, each cell two triangles clockwise seen from that side
    static void AddGrid(Mesh::Data &data, const Math::Vector3 &center, const Math::Vector3 &normal, const Math::Vector3 &down, float width, float height, int cells)
    {
        const Math::Vector3 right = down.Cross(normal);
        const Math::Vector3 corner = center - right * (width * 0.5f) - down * (height * 0.5f);
        const uint32_t first = static_cast<uint32_t>(data.VertexCount());
        const int columns = cells + 1;
        for (int row = 0; row <= cells; row++)
        {
            const float v = static_cast<float>(row) / static_cast<float>(cells);
            for (int column = 0; column <= cells; column++)
            {
                const float u = static_cast<float>(column) / static_cast<float>(cells);
                data.AddVertex(corner + right * (u * width) + down * (v * height), normal, Math::Vector2(u, v));
            }
        }
        for (int row = 0; row < cells; row++)
        {
            for (int column = 0; column < cells; column++)
            {
                const uint32_t topLeft = first + static_cast<uint32_t>(row * columns + column);
                const uint32_t topRight = topLeft + 1;
                const uint32_t bottomLeft = topLeft + static_cast<uint32_t>(columns);
                const uint32_t bottomRight = bottomLeft + 1;
                data.mIndices.insert(data.mIndices.end(), { topLeft, topRight, bottomLeft, topRight, bottomRight, bottomLeft });
            }
        }
    }
}

//==============================================================================================================================================================================

/// generate a cube centered on the origin, the settings have the length of its edges, Size; each face has its own vertices and the whole texture
Expected<Mesh::Data> CubeImporter::Import(const std::filesystem::path &path, const Serialized::Type &settings)
{
    const float size = Hidden::PositiveSetting(settings, "Size", Hidden::cCubeSize);
    const float half = size * 0.5f;

    // the side faces have the top of the texture up, the top face has it toward +Z and the bottom one toward -Z
    Mesh::Data data;
    data.mPositions.reserve(6 * 4);
    data.mNormals.reserve(6 * 4);
    data.mUV0.reserve(6 * 4);
    data.mIndices.reserve(6 * 6);
    const Math::Vector3 down(0.f, -1.f, 0.f);
    Hidden::AddGrid(data, Math::Vector3(0.f, 0.f, half), Math::Vector3(0.f, 0.f, 1.f), down, size, size, 1);
    Hidden::AddGrid(data, Math::Vector3(0.f, 0.f, -half), Math::Vector3(0.f, 0.f, -1.f), down, size, size, 1);
    Hidden::AddGrid(data, Math::Vector3(half, 0.f, 0.f), Math::Vector3(1.f, 0.f, 0.f), down, size, size, 1);
    Hidden::AddGrid(data, Math::Vector3(-half, 0.f, 0.f), Math::Vector3(-1.f, 0.f, 0.f), down, size, size, 1);
    Hidden::AddGrid(data, Math::Vector3(0.f, half, 0.f), Math::Vector3(0.f, 1.f, 0.f), Math::Vector3(0.f, 0.f, -1.f), size, size, 1);
    Hidden::AddGrid(data, Math::Vector3(0.f, -half, 0.f), Math::Vector3(0.f, -1.f, 0.f), Math::Vector3(0.f, 0.f, 1.f), size, size, 1);
    return data;
}

/// generate a square plane centered on the origin, facing +Y, seen from above only, the settings have the length of its sides, Size, and the count of
/// cells along a side, Subdivisions; the top of the texture is toward +Z
Expected<Mesh::Data> PlaneImporter::Import(const std::filesystem::path &path, const Serialized::Type &settings)
{
    const float size = Hidden::PositiveSetting(settings, "Size", Hidden::cPlaneSize);
    const int cells = std::clamp(Importer::SettingInt(settings, "Subdivisions", Hidden::cPlaneSubdivisions), 1, Hidden::cPlaneMaxSubdivisions);

    Mesh::Data data;
    data.mPositions.reserve(static_cast<size_t>(cells + 1) * (cells + 1));
    data.mNormals.reserve(static_cast<size_t>(cells + 1) * (cells + 1));
    data.mUV0.reserve(static_cast<size_t>(cells + 1) * (cells + 1));
    data.mIndices.reserve(static_cast<size_t>(cells) * cells * 6);
    Hidden::AddGrid(data, Math::Vector3(), Math::Vector3(0.f, 1.f, 0.f), Math::Vector3(0.f, 0.f, -1.f), size, size, cells);
    return data;
}

/// generate a capsule centered on the origin along the vertical axis: a cylinder with a half sphere on each end, the settings have its Radius, its Height from
/// the top of a cap to the bottom of the other (at least the diameter, a sphere), its Segments around the axis and the Rings of each cap
Expected<Mesh::Data> CapsuleImporter::Import(const std::filesystem::path &path, const Serialized::Type &settings)
{
    const float radius = Hidden::PositiveSetting(settings, "Radius", Hidden::cCapsuleRadius);
    const float height = (std::max)(Importer::SettingFloat(settings, "Height", Hidden::cCapsuleHeight), 2.f * radius);
    const int segments = (std::max)(Importer::SettingInt(settings, "Segments", Hidden::cCapsuleSegments), 3);
    const int capRings = (std::max)(Importer::SettingInt(settings, "Rings", Hidden::cCapsuleCapRings), 1);
    const float halfCylinder = height * 0.5f - radius;

    // the rows of the profile from the top pole to the bottom one: the rings of the top cap down to its equator, raised by half the cylinder, then the rings of the
    // bottom cap from its equator, lowered by as much; v goes along the profile by its length, the two equators are rows of their own and the cylinder is the band
    // between them, as in the sphere the seam column and the pole rows are duplicated
    const float profileLength = Math::PI * radius + 2.f * halfCylinder;
    const int rows = 2 * (capRings + 1);
    const int columns = segments + 1;
    Mesh::Data data;
    data.mPositions.reserve(static_cast<size_t>(rows) * columns);
    data.mNormals.reserve(static_cast<size_t>(rows) * columns);
    data.mUV0.reserve(static_cast<size_t>(rows) * columns);
    for (int row = 0; row < rows; row++)
    {
        const bool top = row <= capRings;
        const int ring = top ? row : row - (capRings + 1);
        const float theta = (static_cast<float>(ring) / static_cast<float>(capRings) + (top ? 0.f : 1.f)) * Math::PI * 0.5f;
        const float sinTheta = std::sin(theta);
        const float cosTheta = std::cos(theta);
        const float offset = top ? halfCylinder : -halfCylinder;
        const float arc = theta * radius + (top ? 0.f : 2.f * halfCylinder);
        const float v = arc / profileLength;
        for (int segment = 0; segment <= segments; segment++)
        {
            const float u = static_cast<float>(segment) / static_cast<float>(segments);
            const float phi = u * 2.f * Math::PI;
            const Math::Vector3 normal(sinTheta * std::sin(phi), cosTheta, sinTheta * std::cos(phi));
            data.AddVertex(Math::Vector3(normal.x * radius, normal.y * radius + offset, normal.z * radius), normal, Math::Vector2(u, v));
        }
    }

    // two triangles per cell, wound as the sphere's, the triangle of a cell that touches a pole has no area and is left out
    const int bands = rows - 1;
    data.mIndices.reserve(static_cast<size_t>(bands) * segments * 6);
    for (int band = 0; band < bands; band++)
    {
        for (int segment = 0; segment < segments; segment++)
        {
            const uint32_t topLeft = static_cast<uint32_t>(band * columns + segment);
            const uint32_t topRight = topLeft + 1;
            const uint32_t bottomLeft = topLeft + static_cast<uint32_t>(columns);
            const uint32_t bottomRight = bottomLeft + 1;
            if (band > 0)
            {
                data.mIndices.insert(data.mIndices.end(), { topLeft, bottomLeft, topRight });
            }
            if (band < bands - 1)
            {
                data.mIndices.insert(data.mIndices.end(), { topRight, bottomLeft, bottomRight });
            }
        }
    }
    return data;
}

#endif
