//==============================================================================================================================================================================
/// \file
/// \brief     mesh importer, the registry of the importers of meshes, editor only
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================
#ifdef EDITOR

#include "lMeshImporter.h"

using namespace Lumen;

/// Lumen Hidden namespace
namespace Lumen::Hidden
{
    /// the importers of meshes
    static Importer::Registry<Mesh::Data> &MeshImporters()
    {
        // function local, importers can be registered during static initialization
        static Importer::Registry<Mesh::Data> importers("mesh");
        return importers;
    }
}

//==============================================================================================================================================================================

/// register an importer for a key, an exact path or an extension, with the version of what it makes, a key registered again gets the new importer
void MeshImporter::Register(std::string_view key, uint32_t version, Function importer)
{
    Hidden::MeshImporters().Register(key, version, std::move(importer));
}

/// import the mesh of a path, with the importer of its exact path, else the one of its extension, and the importer settings of the meta
Expected<Mesh::Data> MeshImporter::Import(const std::filesystem::path &path, const Serialized::Type &meta)
{
    return Hidden::MeshImporters().Import(path, meta);
}

/// stamp of what an import of a path would make, a hash of its importer, of its version and of the importer settings of the meta
Hash MeshImporter::Stamp(const std::filesystem::path &path, const Serialized::Type &meta)
{
    return Hidden::MeshImporters().Stamp(path, meta);
}

#endif
