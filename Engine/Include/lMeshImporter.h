//==============================================================================================================================================================================
/// \file
/// \brief     mesh importer interface, the importers that make the geometry of a mesh from its source, editor only
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================
#pragma once

#ifdef EDITOR

#include "lExpected.h"
#include "lHash.h"
#include "lMesh.h"
#include "lSerializedData.h"

/// \cond
#include <cstdint>
#include <filesystem>
#include <functional>
#include <string_view>
/// \endcond

/// Lumen namespace
namespace Lumen
{
    /// MeshImporter namespace, the importers of meshes, chosen by the path of the mesh, a game build never imports (its meshes come from the Library)
    namespace MeshImporter
    {
        /// key of the importer settings in a meta, { "Import": { ... } }, the other keys of a meta are not for the importer ("SubAssets" is
        /// reserved for the assets a source holds besides its mesh)
        inline constexpr const char *cImportKey = "Import";

        /// importer, makes the geometry of the mesh of a path, with its importer settings (an object whose missing keys mean their defaults and
        /// whose unknown keys are ignored)
        using Function = std::function<Expected<Mesh::Data>(const std::filesystem::path &path, const Serialized::Type &settings)>;

        /// register an importer for a key, an exact path (a builtin one, "|Procedural|Sphere") or an extension (".glb"), with the version of
        /// what it makes (bump it when its output changes, the meshes it made are imported again), a key registered again gets the new importer
        void Register(std::string_view key, uint32_t version, Function importer);

        /// import the mesh of a path, with the importer of its exact path, else the one of its extension, and the importer settings of the meta
        [[nodiscard]] Expected<Mesh::Data> Import(const std::filesystem::path &path, const Serialized::Type &meta);

        /// stamp of what an import of a path would make, a hash of its importer, of the version of the importer and of the importer settings
        /// of the meta, HASH_INVALID when no importer matches: a mesh whose stamp changed is imported again
        [[nodiscard]] Hash Stamp(const std::filesystem::path &path, const Serialized::Type &meta);

        /// float setting of the importer settings, the fallback when it is missing or not a number
        [[nodiscard]] float SettingFloat(const Serialized::Type &settings, const char *key, float fallback);

        /// integer setting of the importer settings, the fallback when it is missing or not an integer
        [[nodiscard]] int SettingInt(const Serialized::Type &settings, const char *key, int fallback);
    }

    /// SphereImporter namespace, the procedural sphere
    namespace SphereImporter
    {
        /// path of the builtin sphere
        inline constexpr std::string_view cPath = "|Procedural|Sphere";

        /// generate a UV sphere centered on the origin, the settings have its Radius, its Segments around the vertical axis and its Rings from
        /// pole to pole
        [[nodiscard]] Expected<Mesh::Data> Import(const std::filesystem::path &path, const Serialized::Type &settings);
    }

    /// GltfImporter namespace, glTF 2.0 files (.glb, and .gltf with embedded or separate buffers) read with cgltf
    namespace GltfImporter
    {
        /// import every mesh the default scene of the file places, each with its node transform, as one mesh in the left handed space of the
        /// engine, the settings have its Scale, the materials and images of the file are not read
        [[nodiscard]] Expected<Mesh::Data> Import(const std::filesystem::path &path, const Serialized::Type &settings);
    }
}

#endif
