//==============================================================================================================================================================================
/// \file
/// \brief     material importer, the registry of the importers of materials, editor only
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================
#ifdef EDITOR

#include "lMaterialImporter.h"

using namespace Lumen;

/// Lumen Hidden namespace
namespace Lumen::Hidden
{
    /// the importers of materials
    static Importer::Registry<Serialized::Type> &MaterialImporters()
    {
        // function local, importers can be registered during static initialization
        static Importer::Registry<Serialized::Type> importers("material");
        return importers;
    }
}

//==============================================================================================================================================================================

/// register an importer for a key, an exact path or an extension, with the version of what it makes, a key registered again gets the new importer
void MaterialImporter::Register(std::string_view key, uint32_t version, Function importer)
{
    Hidden::MaterialImporters().Register(key, version, std::move(importer));
}

/// import the material of a path, with the importer of its exact path, else the one of its extension, and the importer settings of the meta
Expected<Serialized::Type> MaterialImporter::Import(const std::filesystem::path &path, const Serialized::Type &meta)
{
    return Hidden::MaterialImporters().Import(path, meta);
}

/// stamp of what an import of a path would make, a hash of its importer, of its version and of the importer settings of the meta
Hash MaterialImporter::Stamp(const std::filesystem::path &path, const Serialized::Type &meta)
{
    return Hidden::MaterialImporters().Stamp(path, meta);
}

#endif
