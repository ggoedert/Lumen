//==============================================================================================================================================================================
/// \file
/// \brief     texture importer, the registry of the importers of textures, editor only
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================
#ifdef EDITOR

#include "lTextureImporter.h"

using namespace Lumen;

/// Lumen Hidden namespace
namespace Lumen::Hidden
{
    /// the importers of textures
    static Importer::Registry<Texture::Data> &TextureImporters()
    {
        // function local, importers can be registered during static initialization
        static Importer::Registry<Texture::Data> importers("texture");
        return importers;
    }
}

//==============================================================================================================================================================================

/// register an importer for a key, an exact path or an extension, with the version of what it makes, a key registered again gets the new importer
void TextureImporter::Register(std::string_view key, uint32_t version, Function importer)
{
    Hidden::TextureImporters().Register(key, version, std::move(importer));
}

/// import the texture of a path, with the importer of its exact path, else the one of its extension, and the importer settings of the meta
Expected<Texture::Data> TextureImporter::Import(const std::filesystem::path &path, const Serialized::Type &meta)
{
    return Hidden::TextureImporters().Import(path, meta);
}

/// stamp of what an import of a path would make, a hash of its importer, of its version and of the importer settings of the meta
Hash TextureImporter::Stamp(const std::filesystem::path &path, const Serialized::Type &meta)
{
    return Hidden::TextureImporters().Stamp(path, meta);
}

#endif
