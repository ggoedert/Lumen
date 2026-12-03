//==============================================================================================================================================================================
/// \file
/// \brief     package importer interface, the importers that list the assets inside a package (a source file that holds several assets), editor only
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================
#pragma once

#ifdef EDITOR

#include "lExpected.h"
#include "lHash.h"
#include "lImporter.h"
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
    /// PackageImporter namespace, the importers that list the sub-assets of a package, chosen by its extension, each sub-asset is then imported by
    /// the importer of its type registered for the same extension (TextureImporter, MaterialImporter, MeshImporter)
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
    }
}

#endif
