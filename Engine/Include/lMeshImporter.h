//==============================================================================================================================================================================
/// \file
/// \brief     mesh importer interface, the importers that make the geometry of a mesh from its source, editor only
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================
#pragma once

#ifdef EDITOR

#include "lExpected.h"
#include "lHash.h"
#include "lImporter.h"
#include "lMesh.h"
#include "lSerializedData.h"

/// \cond
#include <cstdint>
#include <filesystem>
#include <string_view>
/// \endcond

/// Lumen namespace
namespace Lumen
{
    /// MeshImporter namespace, the importers of meshes, chosen by the path of the mesh, a game build never imports (its meshes come from the Library)
    namespace MeshImporter
    {
        /// importer, makes the geometry of the mesh of a path, with its importer settings
        using Function = Importer::Registry<Mesh::Data>::Function;

        /// register an importer for a key, with the version of what it makes (bump it when its output changes, imports again), a key registered again gets the new importer
        void Register(std::string_view key, uint32_t version, Function importer);

        /// import the mesh of a path, with the importer of its exact path, else the one of its extension, and the importer settings of the meta
        [[nodiscard]] Expected<Mesh::Data> Import(const std::filesystem::path &path, const Serialized::Type &meta);

        /// stamp of what an import of a path would make, HASH_INVALID when no importer matches: an asset whose stamp changed is imported again
        [[nodiscard]] Hash Stamp(const std::filesystem::path &path, const Serialized::Type &meta);
    }

    /// SphereImporter namespace, the procedural sphere
    namespace SphereImporter
    {
        /// path of the builtin sphere
        inline constexpr std::string_view cPath = "|Procedural|Sphere";

        /// generate a UV sphere centered on the origin, the settings have its Radius, its Segments around the vertical axis and its Rings from pole to pole
        [[nodiscard]] Expected<Mesh::Data> Import(const std::filesystem::path &path, const Serialized::Type &settings);
    }

    /// CubeImporter namespace, the procedural cube
    namespace CubeImporter
    {
        /// path of the builtin cube
        inline constexpr std::string_view cPath = "|Procedural|Cube";

        /// generate a cube centered on the origin, the settings have the length of its edges, Size
        [[nodiscard]] Expected<Mesh::Data> Import(const std::filesystem::path &path, const Serialized::Type &settings);
    }

    /// PlaneImporter namespace, the procedural plane
    namespace PlaneImporter
    {
        /// path of the builtin plane
        inline constexpr std::string_view cPath = "|Procedural|Plane";

        /// generate a square plane centered on the origin facing +Y, the settings have the length of its sides, Size, and the count of cells along a side, Subdivisions
        [[nodiscard]] Expected<Mesh::Data> Import(const std::filesystem::path &path, const Serialized::Type &settings);
    }

    /// CapsuleImporter namespace, the procedural capsule
    namespace CapsuleImporter
    {
        /// path of the builtin capsule
        inline constexpr std::string_view cPath = "|Procedural|Capsule";

        /// generate a capsule centered on the origin along the vertical axis, the settings have its Radius, its Height from end to end, its Segments around
        /// the axis and the Rings of each cap
        [[nodiscard]] Expected<Mesh::Data> Import(const std::filesystem::path &path, const Serialized::Type &settings);
    }
}

#endif
