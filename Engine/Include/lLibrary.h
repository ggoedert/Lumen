//==============================================================================================================================================================================
/// \file
/// \brief     library interface
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================
#pragma once

#include "lDefs.h"
#include "lUUID.h"
#include "lSerializedData.h"

/// \cond
#include <filesystem>
#include <functional>
/// \endcond

/// Lumen namespace
namespace Lumen
{
    /// Library namespace
    namespace Library
    {
        /// initialize library namespace
        void Initialize(const std::filesystem::path &root);

        /// shutdown library namespace
        void Shutdown();

        /// path of the entry of an asset UUID
        std::filesystem::path EntryPath(UUID uuid);

        /// UUIDs of the entries stored in the Library
        std::vector<UUID> Entries();

        /// add the stamp of the source of an entry to the entry, a packed array, before it is written (AssetInfo::SourceStamp), nothing when the
        /// stamp is null
        void StampSource(const Serialized::Type &sourceStamp, Serialized::Type &entry);

        /// reads an entry, only when it is up to date with its source: the entry stores the stamp the source has now (any other, older or newer,
        /// is out of date), a null stamp (no source) is out of date in the editor and not in a game build, the path names the source in the log
        bool Read(UUID uuid, const std::filesystem::path &sourcePath, const Serialized::Type &sourceStamp, Serialized::Type &data);

        /// reads an entry whatever the state of its source
        bool Read(UUID uuid, Serialized::Type &data);

        /// writes an entry
        bool Write(UUID uuid, const Serialized::Type &data);

        /// removes an entry
        bool Remove(UUID uuid);

        /// removes the entries whose UUID is not alive
        void CollectGarbage(const std::function<bool(UUID uuid)> &isAlive);
    };
}
