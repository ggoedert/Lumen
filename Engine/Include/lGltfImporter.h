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
    /// GltfImporter namespace, glTF 2.0 files, each one a package: sub-assets are "Texture/<image>", "Material/<material>" and "Mesh/<mesh>", named by their name in the file
    namespace GltfImporter
    {
        /// list the sub-assets of a glTF file: each image whose pixels are in the file, each material and each mesh
        [[nodiscard]] Expected<PackageImporter::Contents> List(const std::filesystem::path &path, const Serialized::Type &settings);

        /// the scene of a glTF file: the nodes of its default scene that hold a mesh or have one under them, each with its local transform in the left handed space of the engine
        [[nodiscard]] Expected<PackageImporter::Layout> Layout(const std::filesystem::path &path, const Serialized::Type &settings);

        /// import the "Mesh/<mesh>" sub-asset of a glTF file, its primitives as one mesh in its own space, one sub-mesh per material of its primitives
        [[nodiscard]] Expected<Mesh::Data> Import(const std::filesystem::path &path, const Serialized::Type &settings);

        /// import the "Texture/<image>" sub-asset of a glTF file, the PNG or JPEG image decoded like the one of a file
        [[nodiscard]] Expected<Texture::Data> ImportTexture(const std::filesystem::path &path, const Serialized::Type &settings);

        /// import the "Material/<material>" sub-asset of a glTF file, as the data of a .material file
        [[nodiscard]] Expected<Serialized::Type> ImportMaterial(const std::filesystem::path &path, const Serialized::Type &settings);
    }
}

#endif
