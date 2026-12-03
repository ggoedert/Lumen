//==============================================================================================================================================================================
/// \file
/// \brief     glTF importer interface, a glTF file is a package of the meshes, the materials and the images it holds, editor only
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================
#pragma once

#ifdef EDITOR

#include "lExpected.h"
#include "lMesh.h"
#include "lTexture.h"
#include "lPackageImporter.h"
#include "lSerializedData.h"

/// \cond
#include <filesystem>
/// \endcond

/// Lumen namespace
namespace Lumen
{
    /// GltfImporter namespace, glTF 2.0 files (.glb, and .gltf with embedded or separate buffers) read with cgltf, each one a package: its sub-assets
    /// are "Texture/<image>", "Material/<material>" and "Mesh/<mesh>", named by their name in the file (their index when they have none)
    namespace GltfImporter
    {
        /// list the sub-assets of a glTF file: each image whose pixels are in the file (an image a .gltf refers to by its file name is an asset of
        /// its own), each material and each mesh
        [[nodiscard]] Expected<PackageImporter::Contents> List(const std::filesystem::path &path, const Serialized::Type &settings);

        /// import the "Mesh/<mesh>" sub-asset of a glTF file, its primitives as one mesh in its own space (no node transform) and in the left
        /// handed space of the engine, the settings have its Scale (the one of the package applies to every mesh)
        [[nodiscard]] Expected<Mesh::Data> Import(const std::filesystem::path &path, const Serialized::Type &settings);

        /// import the "Texture/<image>" sub-asset of a glTF file, the PNG or JPEG image decoded like the one of a file
        [[nodiscard]] Expected<Texture::Data> ImportTexture(const std::filesystem::path &path, const Serialized::Type &settings);

        /// import the "Material/<material>" sub-asset of a glTF file, as the data of a .material file: the simple diffuse shader, its base color
        /// texture as diffuseTex (the builtin checker when it has none) and its factors as float properties (baseColorR, baseColorG, baseColorB,
        /// baseColorA, metallic, roughness) for the materials to come, nothing draws them yet
        [[nodiscard]] Expected<Serialized::Type> ImportMaterial(const std::filesystem::path &path, const Serialized::Type &settings);
    }
}

#endif
