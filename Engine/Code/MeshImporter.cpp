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
    /// importers by key, the exact paths and the extensions (lower case)
    static StringMap<MeshImporter::Function> &MeshImporters()
    {
        // function local, importers can be registered during static initialization
        static StringMap<MeshImporter::Function> importers;
        return importers;
    }
}

//==============================================================================================================================================================================

/// register an importer for a key, an exact path or an extension, a key registered again gets the new importer
void MeshImporter::Register(std::string_view key, Function importer)
{
    // keys are lower case, extensions are matched whatever their case
    Hidden::MeshImporters().insert_or_assign(ToLower(std::string(key)), std::move(importer));
}

/// import the mesh of a path, with the importer of its exact path, else the one of its extension
Expected<Mesh::Data> MeshImporter::Import(const std::filesystem::path &path, const Serialized::Type &meta)
{
    const StringMap<Function> &importers = Hidden::MeshImporters();
    auto importerIt = importers.find(ToLower(path.generic_string()));
    if (importerIt == importers.end())
    {
        importerIt = importers.find(ToLower(path.extension().generic_string()));
    }
    if ((importerIt == importers.end()) || !importerIt->second)
    {
        return Expected<Mesh::Data>::Unexpected(std::format("No mesh importer for {}", path.generic_string()));
    }
    return importerIt->second(path, meta);
}

#endif
