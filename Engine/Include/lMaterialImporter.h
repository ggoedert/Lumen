//==============================================================================================================================================================================
/// \file
/// \brief     material importer interface, the importers that make a material from a source in another format, editor only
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
#include <string_view>
/// \endcond

/// Lumen namespace
namespace Lumen
{
    /// MaterialImporter namespace, the importers of the materials that have no .material file (the materials of a glTF file), chosen by the path
    /// of the material, a game build never imports (its materials come from the Library)
    namespace MaterialImporter
    {
        /// importer, makes the material of a path with its importer settings, as the unpacked data of a .material file, which the material
        /// deserializes like its own file
        using Function = Importer::Registry<Serialized::Type>::Function;

        /// register an importer for a key, an exact path or an extension (".glb"), with the version of what it makes (bump it when its output
        /// changes, the materials it made are imported again), a key registered again gets the new importer
        void Register(std::string_view key, uint32_t version, Function importer);

        /// import the material of a path, with the importer of its exact path, else the one of its extension, and the importer settings of the meta
        [[nodiscard]] Expected<Serialized::Type> Import(const std::filesystem::path &path, const Serialized::Type &meta);

        /// stamp of what an import of a path would make, a hash of its importer, of the version of the importer and of the importer settings
        /// of the meta, HASH_INVALID when no importer matches: a material whose stamp changed is imported again
        [[nodiscard]] Hash Stamp(const std::filesystem::path &path, const Serialized::Type &meta);
    }
}

#endif
