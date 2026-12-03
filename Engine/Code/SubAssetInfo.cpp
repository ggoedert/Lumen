//==============================================================================================================================================================================
/// \file
/// \brief     SubAssetInfo
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================

#include "lSubAssetInfo.h"

using namespace Lumen;

/// key of the importer settings in a meta, the same one the importers read (Importer::cImportKey, which only exists in editor builds)
static constexpr const char *cImportSettingsKey = "Import";

/// creates a smart pointer version of the SubAssetInfo (custom deletion)
SubAssetInfoPtr SubAssetInfo::MakePtr(const std::filesystem::path &path, Lumen::UUID uuid, HashType type, Serialized::Type meta, Deleter deleter)
{
    return SubAssetInfoPtr(new SubAssetInfo(path, uuid, type, std::move(meta)), std::move(deleter));
}

/// merge the meta of a sub-asset with the one of its package, the importer settings of the package with the ones of the sub-asset over them
Serialized::Type SubAssetInfo::MergeMeta(const Serialized::Type &packageMeta, const Serialized::Type &entry)
{
    Serialized::Type meta = entry.is_object() ? entry : Serialized::Type::object();
    Serialized::Type settings = Serialized::Type::object();
    if (packageMeta.is_object())
    {
        auto packageIt = packageMeta.find(cImportSettingsKey);
        if ((packageIt != packageMeta.end()) && packageIt->is_object())
        {
            settings = *packageIt;
        }
    }
    auto ownIt = meta.find(cImportSettingsKey);
    if ((ownIt != meta.end()) && ownIt->is_object())
    {
        settings.update(*ownIt);
    }
    meta[cImportSettingsKey] = std::move(settings);
    return meta;
}
