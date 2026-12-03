//==============================================================================================================================================================================
/// \file
/// \brief     asset paths, the path of an asset inside a package (a source file that holds several assets) and the keys of its sub-asset entries
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================
#pragma once

#include "lDefs.h"

/// \cond
#include <filesystem>
#include <string>
#include <string_view>
/// \endcond

/// Lumen namespace
namespace Lumen
{
    /// AssetPath namespace, a sub-asset is named by the path of its package, a '|' and its key ("Assets/duck.glb|Texture/DuckSkin"), a '|' is
    /// never part of a file name, a path that starts with one is a builtin asset ("|Procedural|Sphere"), not a sub-asset
    namespace AssetPath
    {
        /// separator of the path of a package and the key of one of its sub-assets
        inline constexpr char cSubAssetSeparator = '|';

        /// key of the sub-asset entries in the meta of a package, an object of "<uuid>": { meta } like the content of a plain .info file
        inline constexpr const char *cSubAssetsKey = "SubAssets";

        /// key of the key of a sub-asset in its meta, "<Kind>/<name>" ("Texture/DuckSkin"), unique in its package
        inline constexpr const char *cSubAssetKeyKey = "Key";

        /// key of the type of a sub-asset in its meta, the qualified name of its asset class ("Lumen::Texture")
        inline constexpr const char *cSubAssetTypeKey = "Type";

        /// position of the separator of a sub-asset path, npos for any other path
        [[nodiscard]] inline size_t SeparatorPosition(std::string_view path)
        {
            return (path.empty() || (path.front() == cSubAssetSeparator)) ? std::string_view::npos : path.find(cSubAssetSeparator);
        }

        /// whether a path names a sub-asset
        [[nodiscard]] inline bool IsSubAsset(const std::filesystem::path &path)
        {
            return SeparatorPosition(path.generic_string()) != std::string_view::npos;
        }

        /// path of the source of an asset, the package of a sub-asset, the path itself for any other asset
        [[nodiscard]] inline std::filesystem::path SourcePath(const std::filesystem::path &path)
        {
            const std::string text = path.generic_string();
            const size_t separator = SeparatorPosition(text);
            return (separator == std::string::npos) ? path : std::filesystem::path(text.substr(0, separator));
        }

        /// key of a sub-asset in its package, empty for any other asset
        [[nodiscard]] inline std::string SubKey(const std::filesystem::path &path)
        {
            const std::string text = path.generic_string();
            const size_t separator = SeparatorPosition(text);
            return (separator == std::string::npos) ? std::string() : text.substr(separator + 1);
        }

        /// path of the sub-asset of a package with a key
        [[nodiscard]] inline std::filesystem::path SubAssetPath(const std::filesystem::path &source, std::string_view key)
        {
            return std::filesystem::path(source.generic_string() + cSubAssetSeparator + std::string(key));
        }
    }
}
