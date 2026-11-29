//==============================================================================================================================================================================
/// \file
/// \brief     importer, what the importers of every asset type share, editor only
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================
#ifdef EDITOR

#include "lImporter.h"

using namespace Lumen;

/// importer settings of a meta, its "Import" object, an empty object when it has none
const Serialized::Type &Importer::Settings(const Serialized::Type &meta)
{
    static const Serialized::Type empty = Serialized::Type::object();
    if (meta.is_object())
    {
        auto settingsIt = meta.find(cImportKey);
        if ((settingsIt != meta.end()) && settingsIt->is_object())
        {
            return *settingsIt;
        }
    }
    return empty;
}

/// stamp of an import, a hash of the key of its importer, of the version of the importer and of the importer settings of the meta
Hash Importer::Stamp(std::string_view key, uint32_t version, const Serialized::Type &meta)
{
    const std::string stamp = std::format("{}|{}|{}", key, version, Settings(meta).dump());
    return HashString(stamp.c_str());
}

/// float setting of the importer settings, the fallback when it is missing or not a number
float Importer::SettingFloat(const Serialized::Type &settings, const char *key, float fallback)
{
    auto it = settings.find(key);
    return ((it != settings.end()) && it->is_number()) ? it->get<float>() : fallback;
}

/// integer setting of the importer settings, the fallback when it is missing or not an integer
int Importer::SettingInt(const Serialized::Type &settings, const char *key, int fallback)
{
    auto it = settings.find(key);
    return ((it != settings.end()) && it->is_number_integer()) ? it->get<int>() : fallback;
}

#endif
