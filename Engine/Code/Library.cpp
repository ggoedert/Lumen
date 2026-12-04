//==============================================================================================================================================================================
/// \file
/// \brief     Library
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================

#include "lLibrary.h"
#include "lFileSystem.h"

/// \cond
#include <charconv>
/// \endcond

using namespace Lumen;

/// Lumen Hidden namespace
namespace Lumen::Hidden
{
    /// source token, the stamp of the source of a Library entry (its last write time and its size)
    const std::string cSourceToken = std::string("Source");

    /// source token packed
    const Hash cSourceTokenPacked = Serialized::PackToken(cSourceToken);

    CLASS_UNIQUE_PTR_DEF(LibraryImpl);

    /// LibraryImpl class
    class LibraryImpl
    {
        CLASS_NO_DEFAULT_CTOR(LibraryImpl);
        CLASS_NO_COPY_MOVE(LibraryImpl);
        CLASS_PTR_UNIQUEMAKER(LibraryImpl);

    public:
        /// constructs a library implementation with its root folder
        explicit LibraryImpl(const std::filesystem::path &root) : mRoot(FileSystem::NormalizeDirPath(root).generic_string()) {}

        /// destroys library
        ~LibraryImpl() = default;

        /// path of the entry of an asset UUID
        std::filesystem::path EntryPath(UUID uuid) const
        {
            return mRoot + UUIDToString(uuid);
        }

        /// UUIDs of the entries stored in the Library
        std::vector<UUID> Entries() const
        {
            std::vector<UUID> uuids;
            for (const auto &file : FileSystem::ListFiles(mRoot))
            {
                UUID uuid = UUIDFromString(file.mName);
                if (file.mAttributes.mFlags.Has(FileSystem::Flag::File) && (uuid != UUID_INVALID))
                {
                    uuids.push_back(uuid);
                }
            }
            return uuids;
        }

        /// add the stamp of the source of an entry to the entry, a packed array, nothing when the stamp is null
        static void StampSource(const Serialized::Type &sourceStamp, Serialized::Type &entry)
        {
            if (!sourceStamp.is_null())
            {
                Serialized::SerializeValue(entry, true, Hidden::cSourceToken, Hidden::cSourceTokenPacked, sourceStamp);
            }
        }

        /// reads an entry, only when it is up to date with its source: the entry stores the stamp the source has now, the path names the source in the log
        bool Read(UUID uuid, const std::filesystem::path &sourcePath, const Serialized::Type &sourceStamp, Serialized::Type &data) const
        {
            // a missing entry is a normal cache miss, stay silent
            const FileSystem::FileAttributes entry = FileSystem::GetAttributes(EntryPath(uuid));
            if (!entry.mFlags.Has(FileSystem::Flag::File))
            {
                return false;
            }

            if (sourceStamp.is_null())
            {
#ifdef EDITOR
                // in the editor the source is the truth, a missing source is always out of date
                Lumen::DebugLog::Detail("Library entry of {} is out of date, it has no source", sourcePath.generic_string());
                return false;
#else
                // in a game build the source may not exist, a missing source is never out of date (the Library is the truth)
                return Read(uuid, data);
#endif
            }

            // up to date only when the entry stores the stamp of now: a source file that was replaced by an older one (a backup, a copy keeps
            // its time) is out of date as much as one that was edited, so is a builtin whose version changed, and an entry without a stamp
            if (!Read(uuid, data))
            {
                return false;
            }
            Serialized::Type stamp;
            if (!Serialized::DeserializeValue(data, true, Hidden::cSourceToken, Hidden::cSourceTokenPacked, stamp) || (stamp != sourceStamp))
            {
                Lumen::DebugLog::Detail("Library entry of {} is out of date", sourcePath.generic_string());
                data = Serialized::Type();
                return false;
            }
            return true;
        }

        /// reads an entry whatever the state of its source
        bool Read(UUID uuid, Serialized::Type &data) const
        {
            return FileSystem::ReadSerializedData(EntryPath(uuid), data);
        }

        /// writes an entry
        bool Write(UUID uuid, const Serialized::Type &data) const
        {
            return FileSystem::WriteSerializedData(EntryPath(uuid), data);
        }

        /// removes an entry
        bool Remove(UUID uuid) const
        {
            const std::filesystem::path entryPath = EntryPath(uuid);
            return FileSystem::Exists(entryPath) && FileSystem::Delete(entryPath);
        }

        /// removes the entries whose UUID is not alive
        void CollectGarbage(const std::function<bool(UUID uuid)> &isAlive) const
        {
            const size_t removed = RemoveEntries([&isAlive](UUID uuid) { return !isAlive(uuid); });
            if (removed > 0)
            {
                Lumen::DebugLog::Info("Removed {} unused Library entries", removed);
            }
        }

    private:
        /// removes the entries the predicate selects, returns how many were removed
        size_t RemoveEntries(const std::function<bool(UUID uuid)> &remove) const
        {
            size_t removed = 0;
            for (UUID uuid : Entries())
            {
                if (remove(uuid))
                {
                    removed += FileSystem::Delete(EntryPath(uuid)) ? 1 : 0;
                }
            }
            return removed;
        }

        /// root folder, normalized with a trailing slash
        const std::string mRoot;
    };

    /// global library implementation pointer
    static LibraryImplUniquePtr gLibraryImpl;
}

//==============================================================================================================================================================================

/// initialize library namespace
void Library::Initialize(const std::filesystem::path &root)
{
    L_ASSERT(!Hidden::gLibraryImpl);
    Hidden::gLibraryImpl = Hidden::LibraryImpl::MakeUniquePtr(root);
}

/// shutdown library namespace
void Library::Shutdown()
{
    L_ASSERT(Hidden::gLibraryImpl);
    Hidden::gLibraryImpl.reset();
}

/// path of the entry of an asset UUID
std::filesystem::path Library::EntryPath(UUID uuid)
{
    L_ASSERT(Hidden::gLibraryImpl);
    return Hidden::gLibraryImpl->EntryPath(uuid);
}

/// UUIDs of the entries stored in the Library
std::vector<UUID> Library::Entries()
{
    L_ASSERT(Hidden::gLibraryImpl);
    return Hidden::gLibraryImpl->Entries();
}

/// reads an entry, only when it is up to date with its source
bool Library::Read(UUID uuid, const std::filesystem::path &sourcePath, const Serialized::Type &sourceStamp, Serialized::Type &data)
{
    L_ASSERT(Hidden::gLibraryImpl);
    return Hidden::gLibraryImpl->Read(uuid, sourcePath, sourceStamp, data);
}

/// add the stamp of the source of an entry to the entry, before the entry is written, nothing when the stamp is null
void Library::StampSource(const Serialized::Type &sourceStamp, Serialized::Type &entry)
{
    L_ASSERT(Hidden::gLibraryImpl);
    Hidden::LibraryImpl::StampSource(sourceStamp, entry);
}

/// reads an entry whatever the state of its source
bool Library::Read(UUID uuid, Serialized::Type &data)
{
    L_ASSERT(Hidden::gLibraryImpl);
    return Hidden::gLibraryImpl->Read(uuid, data);
}

/// writes an entry
bool Library::Write(UUID uuid, const Serialized::Type &data)
{
    L_ASSERT(Hidden::gLibraryImpl);
    return Hidden::gLibraryImpl->Write(uuid, data);
}

/// removes an entry
bool Library::Remove(UUID uuid)
{
    L_ASSERT(Hidden::gLibraryImpl);
    return Hidden::gLibraryImpl->Remove(uuid);
}

/// removes the entries whose UUID is not alive
void Library::CollectGarbage(const std::function<bool(UUID uuid)> &isAlive)
{
    L_ASSERT(Hidden::gLibraryImpl);
    Hidden::gLibraryImpl->CollectGarbage(isAlive);
}
