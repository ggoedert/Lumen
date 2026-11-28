//==============================================================================================================================================================================
/// \file
/// \brief     mesh importer, the registry of the importers of meshes, editor only
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================
#ifdef EDITOR

#include "lMeshImporter.h"
#include "lStringMap.h"

/// \cond
#include <format>
#include <string>
/// \endcond

using namespace Lumen;

/// Lumen Hidden namespace
namespace Lumen::Hidden
{
    /// importer registered for a key
    struct MeshImporterEntry
    {
        /// key, the exact path or the extension, lower case
        std::string mKey;

        /// version of what the importer makes
        uint32_t mVersion = 0;

        /// importer
        MeshImporter::Function mFunction;
    };

    /// importers by key, the exact paths and the extensions (lower case)
    static StringMap<MeshImporterEntry> &MeshImporters()
    {
        // function local, importers can be registered during static initialization
        static StringMap<MeshImporterEntry> importers;
        return importers;
    }

    /// importer of a path, the one of its exact path, else the one of its extension, nullptr when none matches
    static const MeshImporterEntry *FindMeshImporter(const std::filesystem::path &path)
    {
        const StringMap<MeshImporterEntry> &importers = MeshImporters();
        auto importerIt = importers.find(ToLower(path.generic_string()));
        if (importerIt == importers.end())
        {
            importerIt = importers.find(ToLower(path.extension().generic_string()));
        }
        return ((importerIt != importers.end()) && importerIt->second.mFunction) ? &importerIt->second : nullptr;
    }

    /// importer settings of a meta, its "Import" object, an empty object when it has none
    static const Serialized::Type &ImportSettings(const Serialized::Type &meta)
    {
        static const Serialized::Type empty = Serialized::Type::object();
        if (meta.is_object())
        {
            auto settingsIt = meta.find(MeshImporter::cImportKey);
            if ((settingsIt != meta.end()) && settingsIt->is_object())
            {
                return *settingsIt;
            }
        }
        return empty;
    }
}

//==============================================================================================================================================================================

/// register an importer for a key, an exact path or an extension, with the version of what it makes, a key registered again gets the new importer
void MeshImporter::Register(std::string_view key, uint32_t version, Function importer)
{
    // keys are lower case, extensions are matched whatever their case
    std::string lowerKey = ToLower(std::string(key));
    Hidden::MeshImporters().insert_or_assign(lowerKey, Hidden::MeshImporterEntry { lowerKey, version, std::move(importer) });
}

/// import the mesh of a path, with the importer of its exact path, else the one of its extension, and the importer settings of the meta
Expected<Mesh::Data> MeshImporter::Import(const std::filesystem::path &path, const Serialized::Type &meta)
{
    const Hidden::MeshImporterEntry *importer = Hidden::FindMeshImporter(path);
    if (!importer)
    {
        return Expected<Mesh::Data>::Unexpected(std::format("No mesh importer for {}", path.generic_string()));
    }
    return importer->mFunction(path, Hidden::ImportSettings(meta));
}

/// stamp of what an import of a path would make, a hash of its importer, of its version and of the importer settings of the meta
Hash MeshImporter::Stamp(const std::filesystem::path &path, const Serialized::Type &meta)
{
    const Hidden::MeshImporterEntry *importer = Hidden::FindMeshImporter(path);
    if (!importer)
    {
        return HASH_INVALID;
    }
    const std::string stamp = std::format("{}|{}|{}", importer->mKey, importer->mVersion, Hidden::ImportSettings(meta).dump());
    return HashString(stamp.c_str());
}

/// float setting of the importer settings, the fallback when it is missing or not a number
float MeshImporter::SettingFloat(const Serialized::Type &settings, const char *key, float fallback)
{
    auto it = settings.find(key);
    return ((it != settings.end()) && it->is_number()) ? it->get<float>() : fallback;
}

/// integer setting of the importer settings, the fallback when it is missing or not an integer
int MeshImporter::SettingInt(const Serialized::Type &settings, const char *key, int fallback)
{
    auto it = settings.find(key);
    return ((it != settings.end()) && it->is_number_integer()) ? it->get<int>() : fallback;
}

#endif
