//==============================================================================================================================================================================
/// \file
/// \brief     package importer interface, the importers that list the assets inside a package (a source file that holds several assets) and read its scene, editor only
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================
#pragma once

#ifdef EDITOR

#include "lExpected.h"
#include "lHash.h"
#include "lImporter.h"
#include "lMath.h"
#include "lSerializedData.h"

/// \cond
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>
/// \endcond

/// Lumen namespace
namespace Lumen
{
    /// PackageImporter namespace, importers listing package sub-assets by extension; each is imported by its type importer for the extension (Texture/Material/MeshImporter)
    namespace PackageImporter
    {
        /// an asset inside a package
        struct Item
        {
            /// key of the sub-asset, "<Kind>/<name>" ("Texture/DuckSkin"), unique in the package and the same each time the package is listed
            std::string mKey;

            /// type of the sub-asset
            Hash mType = HASH_INVALID;
        };

        /// the assets inside a package, in the order of the package
        using Contents = std::vector<Item>;

        /// lister, the sub-assets of the package of a path, with its importer settings, it reads what the package holds without decoding it
        using Function = Importer::Registry<Contents>::Function;

        /// register a lister for the extension of a package, with the version of what it lists, an extension registered again gets the new lister
        void Register(std::string_view extension, uint32_t version, Function lister);

        /// list the sub-assets of the package of a path, with the importer settings of its meta
        [[nodiscard]] Expected<Contents> List(const std::filesystem::path &path, const Serialized::Type &meta);

        /// whether a lister is registered for the extension of a path
        [[nodiscard]] bool Has(const std::filesystem::path &path);

        /// a node of the scene of a package, a mesh placed with a transform, or a group of nodes
        struct Node
        {
            /// name of the node
            std::string mName;

            /// key of its mesh, "Mesh/<mesh>" as the lister gives it, empty for a node without one
            std::string mMeshKey;

            /// index of its parent in the layout, -1 for a root of the scene of the package
            int mParent = -1;

            /// position relative to its parent, in the left handed space of the engine
            Math::Vector3 mPosition = Math::Vector3(0.f, 0.f, 0.f);

            /// rotation relative to its parent
            Math::Quaternion mRotation = Math::Quaternion::cIdentity;

            /// scale relative to its parent
            Math::Vector3 mScale = Math::Vector3(1.f, 1.f, 1.f);
        };

        /// the scene of a package, the nodes that place its meshes, a parent before its children
        using Layout = std::vector<Node>;

        /// layout reader, the scene of the package of a path, with its importer settings
        using LayoutFunction = Importer::Registry<Layout>::Function;

        /// register a layout reader for the extension of a package, with the version of what it reads, an extension registered again gets the new reader
        void RegisterLayout(std::string_view extension, uint32_t version, LayoutFunction reader);

        /// read the scene of the package of a path, with the importer settings of its meta, an error when no reader is registered for it
        [[nodiscard]] Expected<Layout> ReadLayout(const std::filesystem::path &path, const Serialized::Type &meta);
    }
}

#endif
