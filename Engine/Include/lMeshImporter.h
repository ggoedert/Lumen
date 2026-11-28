//==============================================================================================================================================================================
/// \file
/// \brief     mesh importer interface, the importers that make the geometry of a mesh from its source, editor only
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================
#pragma once

#ifdef EDITOR

#include "lExpected.h"
#include "lMesh.h"
#include "lSerializedData.h"

/// \cond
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
        /// importer, makes the geometry of the mesh of a path, with the meta of its asset info (the settings of the importer, an object
        /// whose missing keys mean their defaults and whose unknown keys are ignored)
        using Function = std::function<Expected<Mesh::Data>(const std::filesystem::path &path, const Serialized::Type &meta)>;

        /// register an importer for a key, an exact path (a builtin one, "|Procedural|Sphere") or an extension (".glb"), a key registered again
        /// gets the new importer
        void Register(std::string_view key, Function importer);

        /// import the mesh of a path, with the importer of its exact path, else the one of its extension
        [[nodiscard]] Expected<Mesh::Data> Import(const std::filesystem::path &path, const Serialized::Type &meta);
    }

    /// SphereImporter namespace, the procedural sphere
    namespace SphereImporter
    {
        /// path of the builtin sphere
        inline constexpr std::string_view cPath = "|Procedural|Sphere";

        /// generate a UV sphere centered on the origin, the meta has its Radius, its Segments around the vertical axis and its Rings from
        /// pole to pole
        [[nodiscard]] Expected<Mesh::Data> Import(const std::filesystem::path &path, const Serialized::Type &meta);
    }
}

#endif
