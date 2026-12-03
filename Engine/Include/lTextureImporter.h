//==============================================================================================================================================================================
/// \file
/// \brief     texture importer interface, the importers that make the pixels of a texture from its source, editor only
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================
#pragma once

#ifdef EDITOR

#include "lExpected.h"
#include "lHash.h"
#include "lImporter.h"
#include "lSerializedData.h"
#include "lTexture.h"

/// \cond
#include <cstdint>
#include <cstddef>
#include <filesystem>
#include <string_view>
/// \endcond

/// Lumen namespace
namespace Lumen
{
    /// TextureImporter namespace, the importers of textures, chosen by the path of the texture, a game build never imports (its textures come
    /// from the Library)
    namespace TextureImporter
    {
        /// importer, makes the pixels of the texture of a path, with its importer settings
        using Function = Importer::Registry<Texture::Data>::Function;

        /// register an importer for a key, an exact path or an extension (".png"), with the version of what it makes (bump it when its output
        /// changes, the textures it made are imported again), a key registered again gets the new importer
        void Register(std::string_view key, uint32_t version, Function importer);

        /// import the texture of a path, with the importer of its exact path, else the one of its extension, and the importer settings of the meta
        [[nodiscard]] Expected<Texture::Data> Import(const std::filesystem::path &path, const Serialized::Type &meta);

        /// stamp of what an import of a path would make, a hash of its importer, of the version of the importer and of the importer settings
        /// of the meta, HASH_INVALID when no importer matches: a texture whose stamp changed is imported again
        [[nodiscard]] Hash Stamp(const std::filesystem::path &path, const Serialized::Type &meta);
    }

    /// ImageImporter namespace, PNG and JPEG images decoded with stb_image, the image of a file and an image inside a package (a glTF file)
    /// decode the same way
    namespace ImageImporter
    {
        /// decode the image of a path into RGBA pixels, whatever its channels (gray, gray and alpha, RGB, RGBA), it has no settings yet
        [[nodiscard]] Expected<Texture::Data> Import(const std::filesystem::path &path, const Serialized::Type &settings);

        /// decode an image in memory into RGBA pixels, whatever its channels, the name of the image is for the errors
        [[nodiscard]] Expected<Texture::Data> Decode(const byte *bytes, size_t size, std::string_view name);
    }
}

#endif
