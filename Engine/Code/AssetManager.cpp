//==============================================================================================================================================================================
/// \file
/// \brief     AssetManager
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================

#include "lAssetManager.h"
#include "lAssetPath.h"
#include "lFileInfo.h"
#include "lSubAssetInfo.h"
#include "lPackageImporter.h"
#include "lLibrary.h"
#include "lEngine.h"

/// \cond
#include <algorithm>
#include <map>
#include <unordered_set>
/// \endcond

using namespace Lumen;

/// Lumen Hidden namespace
namespace Lumen::Hidden
{
    /// asset info token, the asset info stored in a Library entry
    const std::string cAssetInfoToken = std::string("AssetInfo");

    /// asset info token packed
    const Hash cAssetInfoTokenPacked = Serialized::PackToken(cAssetInfoToken);

    /// asset token, the asset data stored in a Library entry
    const std::string cAssetToken = std::string("Asset");

    /// asset token packed
    const Hash cAssetTokenPacked = Serialized::PackToken(cAssetToken);

    /// import stamp token, what an imported asset was imported with (its importer, the version of the importer and its settings)
    const std::string cImportStampToken = std::string("ImportStamp");

    /// import stamp token packed
    const Hash cImportStampTokenPacked = Serialized::PackToken(cImportStampToken);
}

/// how long the change caused by a write made here is waited for, it arrives some frames later
constexpr milliseconds InfoDelayTime { 500 };

/// how long the change caused by a rename made here is waited for, it arrives some frames later
constexpr milliseconds SkipChangeTime { 2000 };

/// Lumen Hidden namespace
namespace Lumen::Hidden
{
    CLASS_UNIQUE_PTR_DEF(AssetManagerImpl);

    /// normalizes a path to the key used by every cache of the asset manager: lexically normalized, forward slashes
    inline std::string Normalize(const std::filesystem::path &path)
    {
        return FileSystem::NormalizeFilePath(path).generic_string();
    }

    /// whether a file name is an asset info file
    inline bool IsInfoName(const std::string &name)
    {
        return (name.size() > 5) && (ToLower(name.substr(name.size() - 5)) == ".info");
    }

    /// whether the source of an asset exists, the package of a sub-asset (a sub-asset path is no file name), the file of any other asset
    inline bool SourceExists(const std::string &key)
    {
        return FileSystem::Exists(AssetPath::SourcePath(key));
    }

    /// AssetManagerImpl class
    class AssetManagerImpl
    {
        CLASS_NO_DEFAULT_CTOR(AssetManagerImpl);
        CLASS_NO_COPY_MOVE(AssetManagerImpl);
        CLASS_PTR_UNIQUEMAKER(AssetManagerImpl);

    public:
        /// constructs an assets implementation with engine
        explicit AssetManagerImpl(const EngineWeakPtr &engine) : mEngine(engine) {}

        /// destroys assets
        ~AssetManagerImpl() = default;

        /// scan all asset folders
        void ScanAll()
        {
#ifndef EDITOR
            // a game build has no builtin infos, and may ship assets without their sources, the Library entries hold their asset infos
            ScanLibrary();
#endif
            Scan("Assets/");
#ifdef EDITOR
            // once per session, right after the first full scan
            if (!mGarbageCollected)
            {
                mGarbageCollected = true;
                CollectLibraryGarbage();
            }
#endif
        }

        /// scan asset info files
        void Scan(const std::filesystem::path &path)
        {
            // one listing per folder, the sibling .info files are looked up in memory
            const std::vector<FileSystem::FileEntry> entries = FileSystem::ListFiles(path);
            std::unordered_set<std::string> names;
            names.reserve(entries.size());
            for (const auto &entry : entries)
            {
                names.insert(entry.mName);
            }

            for (const auto &entry : entries)
            {
                const std::string entryPath = Normalize(path / entry.mName);
                if (!IsInfoName(entry.mName) && names.contains(entry.mName + ".info"))
                {
                    Register(entryPath);
#ifdef EDITOR
                    // a package may have changed while the editor was not running, its sub-asset entries follow what it holds now
                    SyncSubAssets(entryPath);
#endif
                }
                if (entry.mAttributes.mFlags.Has(FileSystem::Flag::Directory))
                {
                    Scan(entryPath);
                }
            }
        }

        /// register an asset factory
        void RegisterFactory(const AssetFactoryPtr &assetFactory)
        {
            // insert asset factory with the given priority
            mAssetFactories.emplace(assetFactory->Priority(), assetFactory);
        }

        /// register the asset type of an extension
        void RegisterType(std::string_view extension, HashType type)
        {
            mAssetTypes.insert_or_assign(ToLower(std::string(extension)), type);
        }

        /// register the extension of a package
        void RegisterPackage(std::string_view extension)
        {
            mPackageExtensions.insert(ToLower(std::string(extension)));
        }

        /// whether a path is the path of a package, by its extension
        [[nodiscard]] bool IsPackage(const std::string &key) const
        {
            return !AssetPath::IsSubAsset(key) && mPackageExtensions.contains(ToLower(std::filesystem::path(key).extension().generic_string()));
        }

        /// the paths of the registered sub-assets of a package, sorted
        [[nodiscard]] std::vector<std::string> SubAssetsOf(const std::string &key) const
        {
            std::vector<std::string> paths;
            const std::string prefix = key + AssetPath::cSubAssetSeparator;
            for (const auto &[path, uuid] : mAssetUUIDs)
            {
                if (path.starts_with(prefix))
                {
                    paths.push_back(path);
                }
            }
            std::sort(paths.begin(), paths.end());
            return paths;
        }

        /// generates a UUID that is not used by any known asset
        UUID NewUUID() const
        {
            UUID uuid;
            do
            {
                uuid = UUIDGenerate();
            }
            while ((uuid == UUID_INVALID) || mAssetPaths.contains(uuid));
            return uuid;
        }

        /// register asset info, reads the UUID from the .info file and maps it to the asset
        void Register(const std::string &path)
        {
            const std::string key = Normalize(path);
            if (mAssetUUIDs.contains(key))
            {
                return;
            }

            const std::filesystem::path infoFile = std::filesystem::path(key).concat(".info");
            Lumen::UUID uuid = UUID_INVALID;
            Serialized::Type data;
            if (!FileSystem::ReadAssetInfo(infoFile, uuid, &data) || (uuid == UUID_INVALID))
            {
                Lumen::DebugLog::Warning("Unable to register asset info {}", infoFile.generic_string());
                return;
            }

            // a UUID must identify one asset, copying an asset together with its .info file creates a duplicate, the builtin range is reserved
            auto owner = mAssetPaths.find(uuid);
            const bool reserved = UUIDIsBuiltin(uuid);
            if (reserved || ((owner != mAssetPaths.end()) && (owner->second != key) && SourceExists(owner->second)))
            {
                const std::string other = reserved ? std::string("the builtin assets") : owner->second;
#ifdef EDITOR
                // the path registered later gets a new UUID, right for a copy made while the editor runs, for a copy made while it was
                // closed the scan order decides, telling the original apart needs a record of the previous owners (the future index)
                const Lumen::UUID fresh = NewUUID();
                if (!FileSystem::WriteAssetInfo(infoFile, fresh, data))
                {
                    Lumen::DebugLog::Error("Duplicate UUID of {} and {}, unable to assign a new UUID to {}", other, key, key);
                    return;
                }
                Lumen::DebugLog::Warning("Duplicate UUID of {} and {}, {} got a new UUID", other, key, key);
                uuid = fresh;
#else
                Lumen::DebugLog::Error("Duplicate UUID of {} and {}, ignoring {}", other, key, key);
                return;
#endif
            }

            // the previous owner of the UUID is gone (the asset was moved while nothing was watching, or a Library entry still has its old
            // path), its path no longer names the asset
            auto previous = mAssetPaths.find(uuid);
            if ((previous != mAssetPaths.end()) && (previous->second != key))
            {
                mAssetUUIDs.erase(previous->second);
                mAssetInfos.erase(previous->second);
            }

            mAssetPaths[uuid] = key;
            mAssetUUIDs[key] = uuid;

            // the sub-assets of a package are in the same .info file
            if (IsPackage(key))
            {
                RegisterSubAssets(key, infoFile, uuid, data);
            }
        }

        /// register the sub-assets of a package from the entries of its meta, "SubAssets": { "<uuid>": { "Key": ..., "Type": ..., ... } }, the
        /// UUID of an entry follows the rule of the UUID of a file (a package copied with its .info file gives the copy new ones), the sub-assets
        /// the meta no longer has are removed in the editor, a game build keeps the ones of its Library entries
        void RegisterSubAssets(const std::string &key, const std::filesystem::path &infoFile, Lumen::UUID packageUUID, Serialized::Type &meta)
        {
            std::unordered_set<std::string> registered;
            [[maybe_unused]] bool renewed = false;
            auto entriesIt = meta.find(AssetPath::cSubAssetsKey);
            if ((entriesIt != meta.end()) && entriesIt->is_object())
            {
                Serialized::Type entries = Serialized::Type::object();
                for (const auto &item : entriesIt->items())
                {
                    Lumen::UUID uuid = UUIDFromString(item.key());
                    const Serialized::Type &entry = item.value();
                    auto keyIt = entry.is_object() ? entry.find(AssetPath::cSubAssetKeyKey) : entry.end();
                    auto typeIt = entry.is_object() ? entry.find(AssetPath::cSubAssetTypeKey) : entry.end();
                    if ((uuid == UUID_INVALID) || (keyIt == entry.end()) || !keyIt->is_string() || keyIt->get<std::string>().empty() ||
                        (typeIt == entry.end()) || !typeIt->is_string())
                    {
                        Lumen::DebugLog::Warning("Sub-asset entry {} of {} is unusable, skipped", item.key(), infoFile.generic_string());
                        continue;
                    }
                    const std::string subKey = Normalize(AssetPath::SubAssetPath(key, keyIt->get<std::string>()));
                    if (registered.contains(subKey))
                    {
                        Lumen::DebugLog::Warning("Sub-asset {} has two entries in {}, the second one is skipped", subKey, infoFile.generic_string());
                        continue;
                    }

                    // the same rule as the UUID of a file, a sibling or the package itself already holds the UUID of an entry copied by hand
                    auto owner = mAssetPaths.find(uuid);
                    if (UUIDIsBuiltin(uuid) || ((owner != mAssetPaths.end()) && (owner->second != subKey) && SourceExists(owner->second)))
                    {
                        const std::string other = UUIDIsBuiltin(uuid) ? std::string("the builtin assets") : owner->second;
#ifdef EDITOR
                        Lumen::UUID fresh = UUID_INVALID;
                        do
                        {
                            fresh = NewUUID();
                        }
                        while (entries.contains(UUIDToString(fresh)) || (fresh == packageUUID));
                        Lumen::DebugLog::Warning("Duplicate UUID of {} and {}, {} got a new UUID", other, subKey, subKey);
                        uuid = fresh;
                        renewed = true;
#else
                        Lumen::DebugLog::Error("Duplicate UUID of {} and {}, ignoring {}", other, subKey, subKey);
                        continue;
#endif
                    }

                    // the previous owner of the UUID is gone, as for a file
                    auto previous = mAssetPaths.find(uuid);
                    if ((previous != mAssetPaths.end()) && (previous->second != subKey))
                    {
                        mAssetUUIDs.erase(previous->second);
                        mAssetInfos.erase(previous->second);
                        mSubAssetTypes.erase(previous->second);
                    }

                    // a sub-asset that had another UUID (its entry was edited) leaves it
                    auto former = mAssetUUIDs.find(subKey);
                    if ((former != mAssetUUIDs.end()) && (former->second != uuid))
                    {
                        mAssetPaths.erase(former->second);
#ifdef EDITOR
                        Library::Remove(former->second);
#endif
                    }

                    mAssetPaths[uuid] = subKey;
                    mAssetUUIDs[subKey] = uuid;
                    mSubAssetTypes.insert_or_assign(subKey, EncodeType(typeIt->get<std::string>().c_str()));
                    registered.insert(subKey);
                    entries[UUIDToString(uuid)] = entry;
                }
#ifdef EDITOR
                if (renewed)
                {
                    meta[AssetPath::cSubAssetsKey] = entries;
                    if (!FileSystem::WriteAssetInfo(infoFile, packageUUID, meta))
                    {
                        Lumen::DebugLog::Error("Unable to write the new UUIDs of the sub-assets of {}", key);
                    }
                }
#endif
            }

#ifdef EDITOR
            for (const std::string &subKey : SubAssetsOf(key))
            {
                if (!registered.contains(subKey))
                {
                    Remove(subKey);
                }
            }
#endif
        }

        /// drops what is cached for a path that changed on disk: the loaded instance and the asset info, the ones of the sub-assets of a package too
        void Invalidate(const std::string &path)
        {
            const std::string key = Normalize(path);
            mLoaded.erase(key);
            mAssetInfos.erase(key);
            for (const std::string &subKey : SubAssetsOf(key))
            {
                mLoaded.erase(subKey);
                mAssetInfos.erase(subKey);
            }
        }

        /// rename asset info
        void Rename(const std::string &oldPath, const std::string &newPath)
        {
            const std::string oldKey = Normalize(oldPath);
            const std::string newKey = Normalize(newPath);

            // instances and infos are keyed by path (and an asset knows its path), they are recreated on demand
            Invalidate(oldKey);
            Invalidate(newKey);

            // the UUID stays, so does the Library entry
            auto assetUUIDIt = mAssetUUIDs.find(oldKey);
            if (assetUUIDIt != mAssetUUIDs.end())
            {
                const Lumen::UUID uuid = assetUUIDIt->second;
                mAssetUUIDs.erase(assetUUIDIt);
                mAssetUUIDs[newKey] = uuid;
                mAssetPaths[uuid] = newKey;
            }

            // the sub-assets of a package move with it and keep their UUIDs (the Library entry stores the path, it is written again on load)
            for (const std::string &oldSubKey : SubAssetsOf(oldKey))
            {
                const std::string newSubKey = newKey + oldSubKey.substr(oldKey.size());
                const Lumen::UUID uuid = mAssetUUIDs[oldSubKey];
                mAssetUUIDs.erase(oldSubKey);
                mAssetUUIDs[newSubKey] = uuid;
                mAssetPaths[uuid] = newSubKey;
                auto typeIt = mSubAssetTypes.find(oldSubKey);
                if (typeIt != mSubAssetTypes.end())
                {
                    const HashType type = typeIt->second;
                    mSubAssetTypes.erase(typeIt);
                    mSubAssetTypes.insert_or_assign(newSubKey, type);
                }
            }
        }

        /// remove asset info, the sub-assets of a package too
        void Remove(const std::string &path)
        {
            const std::string key = Normalize(path);
            for (const std::string &subKey : SubAssetsOf(key))
            {
                Remove(subKey);
            }
            Invalidate(key);
            mSubAssetTypes.erase(key);

            auto assetUUIDIt = mAssetUUIDs.find(key);
            if (assetUUIDIt != mAssetUUIDs.end())
            {
                const Lumen::UUID uuid = assetUUIDIt->second;
                mAssetPaths.erase(uuid);
                mAssetUUIDs.erase(assetUUIDIt);
#ifdef EDITOR
                // the cached data of an asset that is gone (or is about to be given a new UUID) is garbage
                Library::Remove(uuid);
#endif
            }
        }

        /// create or get assetinfo
        Expected<AssetInfoPtr> GetAssetInfo(const std::filesystem::path &path)
        {
            const std::string key = Normalize(path);
            auto assetInfoIt = mAssetInfos.find(key);
            if (assetInfoIt != mAssetInfos.end())
            {
                if (auto ptr = assetInfoIt->second.lock())
                {
                    return ptr;
                }
                mAssetInfos.erase(assetInfoIt);
            }

            // a sub-asset has its entry in the .info file of its package
            if (AssetPath::IsSubAsset(key))
            {
                return GetSubAssetInfo(key);
            }

            // custom deleter, cleans up the cache when the last AssetInfoPtr is destroyed
            // it goes through the global pointer (not this) so an info that outlives the asset manager is still safe to destroy,
            // and only drops an expired entry, the key may already map to a newer info (after an Invalidate)
            auto deleter = [key](FileInfo *ptr)
            {
                delete ptr;
                ForgetAssetInfo(key);
            };

            // the asset type comes from the extension of the source
            auto typeIt = mAssetTypes.find(ToLower(std::filesystem::path(key).extension().generic_string()));
            HashType hashType = (typeIt != mAssetTypes.end()) ? typeIt->second : GetHashType(HASH_INVALID);
            FileInfoPtr assetInfoPtr = FileInfo::MakePtr(key, hashType, deleter);

            const std::filesystem::path infoFile = std::filesystem::path(key).concat(".info");
            [[maybe_unused]] bool created = false;
            if (!FileSystem::Exists(infoFile))
            {
#ifdef EDITOR
                // only an existing source gets an asset info file
                if (!FileSystem::Exists(key))
                {
                    return Expected<AssetInfoPtr>::Unexpected(std::format("Asset not found, {}", key));
                }

                // register assetinfo
                do
                {
                    assetInfoPtr->Initialize();
                }
                while ((assetInfoPtr->UUID() == UUID_INVALID) || mAssetPaths.contains(assetInfoPtr->UUID()));
                if (!assetInfoPtr->Save())
                {
                    return Expected<AssetInfoPtr>::Unexpected("Failed to save asset info");
                }

                // register assetinfo in caches
                mAssetPaths[assetInfoPtr->UUID()] = key;
                mAssetUUIDs[key] = assetInfoPtr->UUID();

                DebugLog::Info("Created asset info file: {}", infoFile.generic_string());
                created = true;
#else
                // a game build never writes into the assets
                return Expected<AssetInfoPtr>::Unexpected(std::format("Missing asset info file, {}", infoFile.generic_string()));
#endif
            }
            else
            {
                // resolves a duplicate UUID (which rewrites the .info file) before the info is read
                Register(key);
                if (!assetInfoPtr->Load())
                {
                    return Expected<AssetInfoPtr>::Unexpected("Failed to load asset info");
                }
            }

            mAssetInfos[key] = assetInfoPtr;
#ifdef EDITOR
            // a new package gets the entries of its sub-assets
            if (created)
            {
                SyncSubAssets(key);
            }
#endif
            return assetInfoPtr;
        }

        /// create the asset info of a sub-asset, from its entry in the .info file of its package, with the importer settings of the package under its own
        Expected<AssetInfoPtr> GetSubAssetInfo(const std::string &key)
        {
            auto uuidIt = mAssetUUIDs.find(key);
            if (uuidIt == mAssetUUIDs.end())
            {
                return Expected<AssetInfoPtr>::Unexpected(std::format("Asset not found, {}", key));
            }
            const Lumen::UUID uuid = uuidIt->second;
            const std::filesystem::path source = AssetPath::SourcePath(key);
            auto packageExpected = GetAssetInfo(source);
            if (!packageExpected)
            {
                return packageExpected;
            }
            const Serialized::Type &packageMeta = packageExpected.Value()->Meta();
            auto entriesIt = packageMeta.find(AssetPath::cSubAssetsKey);
            auto entryIt = ((entriesIt != packageMeta.end()) && entriesIt->is_object()) ? entriesIt->find(UUIDToString(uuid)) : packageMeta.end();
            if ((entriesIt == packageMeta.end()) || !entriesIt->is_object() || (entryIt == entriesIt->end()))
            {
                return Expected<AssetInfoPtr>::Unexpected(std::format("The asset info file of {} has no entry for {}", source.generic_string(), key));
            }
            auto typeIt = mSubAssetTypes.find(key);
            const HashType type = (typeIt != mSubAssetTypes.end()) ? typeIt->second : GetHashType(HASH_INVALID);

            // the same cache as the asset info of a file
            auto deleter = [key](SubAssetInfo *ptr)
            {
                delete ptr;
                ForgetAssetInfo(key);
            };
            SubAssetInfoPtr assetInfoPtr = SubAssetInfo::MakePtr(key, uuid, type, SubAssetInfo::MergeMeta(packageMeta, *entryIt), deleter);
            mAssetInfos[key] = assetInfoPtr;
            return AssetInfoPtr(assetInfoPtr);
        }

        /// update asset info
        bool UpdateAssetInfo(const std::string &path)
        {
            auto assetInfoExpected = GetAssetInfo(path);
            if (!assetInfoExpected.HasValue())
            {
                DebugLog::Error("Unable to acquire asset info for file: {}, error: {}", path, assetInfoExpected.Error());
                return false;
            }
            return true;
        }

        /// load asset
        Expected<AssetPtr> Load(HashType type, const std::filesystem::path &path)
        {
            const std::string key = Normalize(path);

            // shared instance still alive?
            auto loadedIt = mLoaded.find(key);
            if (loadedIt != mLoaded.end())
            {
                if (AssetPtr loaded = loadedIt->second.lock())
                {
                    if (static_cast<Hash>(loaded->Type()) == static_cast<Hash>(type))
                    {
                        return loaded;
                    }
                }
                else
                {
                    mLoaded.erase(loadedIt);
                }
            }

            // ask the factories in priority order, keep the reason of the last failure
            std::string lastError;
            for (auto &priorityFactory : mAssetFactories)
            {
                auto &assetFactory = priorityFactory.second;
                if (!assetFactory->Exists(key))
                {
                    continue;
                }
                auto assetExpected = assetFactory->Load(mEngine, type, key);
                if (!assetExpected)
                {
                    lastError = assetExpected.Error();
                    continue;
                }

                AssetPtr asset = assetExpected.Value();
                AssignUUID(*asset);
                if (asset->Shareable())
                {
                    PurgeLoaded();
                    mLoaded[key] = asset;
                }
                return asset;
            }

            return Expected<AssetPtr>::Unexpected(lastError.empty() ? std::format("Asset not found, {}", key) : lastError);
        }

        /// load asset from asset info
        Expected<AssetPtr> Load(const AssetInfoPtr &assetInfo)
        {
            if (!assetInfo)
            {
                return Expected<AssetPtr>::Unexpected("Invalid asset info");
            }
            if (static_cast<Hash>(assetInfo->Type()) == HASH_INVALID)
            {
                return Expected<AssetPtr>::Unexpected(std::format("No asset type registered for {}", assetInfo->Path().generic_string()));
            }
            return Load(assetInfo->Type(), assetInfo->Path());
        }

        /// load the asset of a serialized reference, the one that has the UUID
        Expected<AssetPtr> LoadReference(HashType type, const Serialized::Type &in, bool packed)
        {
            // a reference is the UUID alone, 8 bytes in packed data and its string otherwise
            Lumen::UUID uuid = UUID_INVALID;
            if (packed)
            {
                if (in.is_binary() && (in.get_binary().size() == sizeof(uuid)))
                {
                    std::memcpy(&uuid, in.get_binary().data(), sizeof(uuid));
                }
            }
            else if (in.is_string())
            {
                uuid = UUIDFromString(in.get<std::string>());
            }
            if (uuid == UUID_INVALID)
            {
                return Expected<AssetPtr>::Unexpected(packed ? std::string("Asset reference is not a UUID") : std::format("Asset reference is not a UUID, {}", in.dump()));
            }

            auto pathIt = mAssetPaths.find(uuid);
            if (pathIt == mAssetPaths.end())
            {
                return Expected<AssetPtr>::Unexpected(std::format("No asset has the UUID {}", UUIDToString(uuid)));
            }
            return Load(type, pathIt->second);
        }

        /// load the state of an asset from its library entry
        bool LoadFromLibrary(Asset &asset)
        {
            if (!asset.SupportsLibrary())
            {
                return false;
            }
            AssetInfoPtr assetInfo = AssetInfoOf(asset);
            if (!assetInfo)
            {
                return false;
            }

            // Library entries are always packed, they hold the asset info and the asset
            Serialized::Type entry;
            if (!Library::Read(assetInfo->UUID(), assetInfo->Path(), assetInfo->SourceStamp(), entry))
            {
                return false;
            }
            Serialized::Type infoData;
            Serialized::Type data;
            if (!Serialized::DeserializeValue(entry, true, Hidden::cAssetInfoToken, Hidden::cAssetInfoTokenPacked, infoData) ||
                !Serialized::DeserializeValue(entry, true, Hidden::cAssetToken, Hidden::cAssetTokenPacked, data))
            {
                Lumen::DebugLog::Warning("Library entry of {} is broken", assetInfo->Path().generic_string());
                return false;
            }

            // the stored asset info must be the one of the asset, an entry written before a rename still has the old path
            Lumen::UUID entryUUID = UUID_INVALID;
            std::filesystem::path entryPath;
            Hash entryType = HASH_INVALID;
            if (!AssetInfo::Deserialize(infoData, true, entryUUID, entryPath, entryType))
            {
                Lumen::DebugLog::Warning("Library entry of {} has an incomplete asset info, it is rebuilt", assetInfo->Path().generic_string());
                return false;
            }
            if ((entryUUID != assetInfo->UUID()) || (Normalize(entryPath) != Normalize(assetInfo->Path())) ||
                (entryType != static_cast<Hash>(assetInfo->Type())))
            {
                Lumen::DebugLog::Detail("Library entry of {} does not match its asset info", assetInfo->Path().generic_string());
                return false;
            }

#ifdef EDITOR
            // the source did not change but its .info or its importer may have: a routine rebuild, the source replaces the entry, a game build
            // never imports and keeps what it has
            Serialized::Type stampData;
            const Hash entryStamp =
                (Serialized::DeserializeValue(entry, true, Hidden::cImportStampToken, Hidden::cImportStampTokenPacked, stampData) && stampData.is_number_unsigned())
                ? stampData.get<Hash>() : HASH_INVALID;
            if (entryStamp != asset.ImportStamp())
            {
                Lumen::DebugLog::Detail("Library entry of {} is out of date, the import settings or the importer changed", assetInfo->Path().generic_string());
                return false;
            }
#endif

            try
            {
                asset.Deserialize(data, true);
            }
            catch (const std::exception &e)
            {
                // fall back to the source, which then replaces the entry
                Lumen::DebugLog::Warning("Library entry of {} is unusable, {}", assetInfo->Path().generic_string(), e.what());
                return false;
            }
            asset.SetUUID(assetInfo->UUID());
            Lumen::DebugLog::Detail("Loaded {} from the Library", assetInfo->Path().generic_string());
            return true;
        }

        /// write the library entry of an asset, call after its source was written
        bool UpdateLibrary(const Asset &asset)
        {
            if (!asset.SupportsLibrary())
            {
                return false;
            }
            AssetInfoPtr assetInfo = AssetInfoOf(asset);
            if (!assetInfo)
            {
                return false;
            }

            Serialized::Type data;
            try
            {
                // Library entries are always packed
                asset.Serialize(data, true);
            }
            catch (const std::exception &e)
            {
                // an asset can be unable to serialize at a given moment (a texture whose pixels were already uploaded)
                Lumen::DebugLog::Detail("Library entry of {} not written, {}", assetInfo->Path().generic_string(), e.what());
                return false;
            }

            // the asset info goes with the asset, a game build recreates the asset info from the entry alone
            Serialized::Type infoData;
            assetInfo->Serialize(infoData, true);
            Serialized::Type entry = Serialized::Type::array();
            Serialized::SerializeValue(entry, true, Hidden::cAssetInfoToken, Hidden::cAssetInfoTokenPacked, infoData);
            Serialized::SerializeValue(entry, true, Hidden::cAssetToken, Hidden::cAssetTokenPacked, data);

            // what only the editor reads goes after the asset, apart from it: the stamps that tell whether the entry is still up to date
            Library::StampSource(assetInfo->SourceStamp(), entry);
#ifdef EDITOR
            if (const Hash importStamp = asset.ImportStamp(); importStamp != HASH_INVALID)
            {
                Serialized::SerializeValue(entry, true, Hidden::cImportStampToken, Hidden::cImportStampTokenPacked, importStamp);
            }
#endif
            return Library::Write(assetInfo->UUID(), entry);
        }

        /// load the state of an asset: its Library entry while it is up to date, else its source (Asset::Load), which writes the entry again
        bool LoadAsset(Asset &asset)
        {
            if (LoadFromLibrary(asset))
            {
                return true;
            }

            // no source to fall back to, a builtin asset (or one a game build only has in the Library), the source of a sub-asset is its package
            const std::filesystem::path source = AssetPath::SourcePath(asset.Path());
            if (!FileSystem::Exists(source))
            {
                return false;
            }

            // note the source time before it is read, see below
            const auto sourceTime = FileSystem::GetAttributes(source).mLastWrite;

            // make the asset from its source
            if (!asset.Load())
            {
                return false;
            }

            // refresh the library, an asset that can not be cached now (a placeholder) is not written
            AssignUUID(asset);
            if (UpdateLibrary(asset) && (FileSystem::GetAttributes(source).mLastWrite != sourceTime))
            {
                // the source changed while it was read, the new entry has the stamp of the new source but holds the old data
                Library::Remove(asset.GetUUID());
            }
            return true;
        }

        /// make an asset from a source in our own format, read and deserialized
        bool DeserializeSource(Asset &asset)
        {
            const std::filesystem::path &path = asset.Path();
            Serialized::Type data;
            if (!FileSystem::ReadSerializedData(path, data))
            {
                return false;
            }
            try
            {
                asset.Deserialize(data, FileSystem::IsPacked(path));
            }
            catch (const std::exception &e)
            {
                Lumen::DebugLog::Error("Unable to deserialize {}, {}", path.generic_string(), e.what());
                return false;
            }
            return true;
        }

#ifdef EDITOR
        /// subscribe a callback to the reloads of assets
        Id::Type SubscribeReload(ReloadSubscription::ReloadCallback callback)
        {
            const Id::Type id = mReloadIds.Next();
            mReloadCallbacks.emplace(id, std::move(callback));
            return id;
        }

        /// unsubscribe a callback from the reloads of assets
        void UnsubscribeReload(Id::Type id)
        {
            mReloadCallbacks.erase(id);
        }

        /// tell the holders of assets that the source of an asset changed or moved
        void NotifyReload(const std::string &oldPath, const std::string &path)
        {
            // a callback loads assets, and their holders subscribe and unsubscribe while it runs, so the loop goes over the subscriptions
            // that were here when it began, and skips one that is gone
            std::vector<Id::Type> ids;
            ids.reserve(mReloadCallbacks.size());
            for (const auto &entry : mReloadCallbacks)
            {
                ids.push_back(entry.first);
            }
            const std::string oldKey = Normalize(oldPath);
            const std::string key = Normalize(path);
            for (Id::Type id : ids)
            {
                auto callbackIt = mReloadCallbacks.find(id);
                if (callbackIt != mReloadCallbacks.end())
                {
                    const ReloadSubscription::ReloadCallback callback = callbackIt->second;
                    callback(oldKey, key);
                }
            }
        }

        /// register the asset info of a builtin asset, defined in code, its UUID is in the reserved builtin range
        void RegisterBuiltin(const AssetInfoPtr &assetInfo)
        {
            const std::string key = Normalize(assetInfo->Path());
            const Lumen::UUID uuid = assetInfo->UUID();
            if (!assetInfo->Builtin())
            {
                Lumen::DebugLog::Error("Builtin asset {} has the UUID {}, outside of the reserved builtin range", key, UUIDToString(uuid));
                return;
            }
            if (mAssetUUIDs.contains(key))
            {
                Lumen::DebugLog::Error("Builtin asset {} is already registered", key);
                return;
            }
            auto owner = mAssetPaths.find(uuid);
            if (owner != mAssetPaths.end())
            {
                // static UUIDs are written in the source code, a clash is a programming error
                Lumen::DebugLog::Error("Builtin asset {} has the UUID {} of {}", key, UUIDToString(uuid), owner->second);
                return;
            }
            PinInfo(key, assetInfo);
        }

        /// get the type of the asset of a path, the one of its extension or the one of the builtin asset it names
        [[nodiscard]] Hash GetAssetType(const std::filesystem::path &path) const
        {
            const std::string key = Normalize(path);
            if (AssetPath::IsSubAsset(key))
            {
                // the type of a sub-asset is in its entry
                auto subTypeIt = mSubAssetTypes.find(key);
                return (subTypeIt != mSubAssetTypes.end()) ? static_cast<Hash>(subTypeIt->second) : HASH_INVALID;
            }
            auto typeIt = mAssetTypes.find(ToLower(std::filesystem::path(key).extension().generic_string()));
            if (typeIt != mAssetTypes.end())
            {
                return static_cast<Hash>(typeIt->second);
            }
            for (const AssetInfoPtr &assetInfo : mPinnedInfos)
            {
                if (Normalize(assetInfo->Path()) == key)
                {
                    return static_cast<Hash>(assetInfo->Type());
                }
            }
            return HASH_INVALID;
        }

        /// list the paths of the known assets of a type, sorted
        [[nodiscard]] std::vector<std::string> ListAssets(Hash type) const
        {
            std::vector<std::string> paths;
            for (const auto &[key, uuid] : mAssetUUIDs)
            {
                if (GetAssetType(key) == type)
                {
                    paths.push_back(key);
                }
            }
            std::sort(paths.begin(), paths.end());
            return paths;
        }

        /// removes Library entries that no asset owns (assets deleted while the editor was not running, interrupted writes)
        void CollectLibraryGarbage()
        {
            // no source asset registered usually means the assets could not be read at all, never touch the cache in that case
            if (mAssetPaths.size() <= mPinnedInfos.size())
            {
                return;
            }
            // a package has no Library entry of its own, its sub-assets have them
            Library::CollectGarbage([this](UUID uuid)
            {
                auto pathIt = mAssetPaths.find(uuid);
                return (pathIt != mAssetPaths.end()) && !IsPackage(pathIt->second);
            });
        }

        /// update the sub-asset entries of a package to what its source holds now: a key that is still there keeps its UUID and its meta, a new
        /// key gets a new UUID, an entry whose key is gone is dropped (its Library entry with it), the .info file is written only when the entries changed
        void SyncSubAssets(const std::string &path)
        {
            const std::string key = Normalize(path);
            if (!IsPackage(key) || !PackageImporter::Has(key) || !FileSystem::Exists(key) ||
                !FileSystem::Exists(std::filesystem::path(key).concat(".info")))
            {
                return;
            }
            auto assetInfoExpected = GetAssetInfo(key);
            if (!assetInfoExpected)
            {
                Lumen::DebugLog::Warning("Unable to update the sub-assets of {}, {}", key, assetInfoExpected.Error());
                return;
            }
            // the asset info of a file is a FileInfo
            FileInfoPtr fileInfo = static_pointer_cast<FileInfo>(assetInfoExpected.Value());
            Serialized::Type meta = fileInfo->Meta();
            auto contentsExpected = PackageImporter::List(key, meta);
            if (!contentsExpected)
            {
                Lumen::DebugLog::Warning("Unable to list the sub-assets of {}, {}", key, contentsExpected.Error());
                return;
            }

            // the entries there are, by key
            std::unordered_map<std::string, std::pair<std::string, Serialized::Type>> previous;
            const Serialized::Type current = (meta.contains(AssetPath::cSubAssetsKey) && meta[AssetPath::cSubAssetsKey].is_object()) ?
                meta[AssetPath::cSubAssetsKey] : Serialized::Type::object();
            for (const auto &item : current.items())
            {
                const Serialized::Type &entry = item.value();
                auto keyIt = entry.is_object() ? entry.find(AssetPath::cSubAssetKeyKey) : entry.end();
                if ((keyIt != entry.end()) && keyIt->is_string())
                {
                    previous.try_emplace(keyIt->get<std::string>(), item.key(), entry);
                }
            }

            // the entries there should be, in the order of the package
            Serialized::Type entries = Serialized::Type::object();
            for (const PackageImporter::Item &item : contentsExpected.Value())
            {
                const std::string typeName = DecodeType(item.mType);
                auto previousIt = previous.find(item.mKey);
                if (previousIt != previous.end())
                {
                    Serialized::Type entry = previousIt->second.second;
                    entry[AssetPath::cSubAssetTypeKey] = typeName;
                    entries[previousIt->second.first] = entry;
                    continue;
                }
                Lumen::UUID uuid = UUID_INVALID;
                do
                {
                    uuid = NewUUID();
                }
                while (entries.contains(UUIDToString(uuid)) || current.contains(UUIDToString(uuid)));
                Serialized::Type entry = Serialized::Type::object();
                entry[AssetPath::cSubAssetKeyKey] = item.mKey;
                entry[AssetPath::cSubAssetTypeKey] = typeName;
                entry[Importer::cImportKey] = Serialized::Type::object();
                entries[UUIDToString(uuid)] = entry;
            }
            if (entries == current)
            {
                return;
            }

            // the .info file of the package, then the sub-assets it names now
            if (entries.empty())
            {
                meta.erase(AssetPath::cSubAssetsKey);
            }
            else
            {
                meta[AssetPath::cSubAssetsKey] = entries;
            }
            fileInfo->SetMeta(meta);
            if (!fileInfo->Save())
            {
                Lumen::DebugLog::Error("Unable to write the sub-assets of {}", key);
                return;
            }
            Lumen::DebugLog::Info("Updated the sub-assets of {}, {} of them", key, entries.size());
            RegisterSubAssets(key, std::filesystem::path(key).concat(".info"), fileInfo->UUID(), meta);
            for (const std::string &subKey : SubAssetsOf(key))
            {
                // their asset infos hold the meta they had
                mAssetInfos.erase(subKey);
            }
        }

        /// read the sub-asset entries of a package again, after its .info file changed
        void RefreshSubAssets(const std::string &path)
        {
            const std::string key = Normalize(path);
            auto uuidIt = mAssetUUIDs.find(key);
            if (!IsPackage(key) || (uuidIt == mAssetUUIDs.end()))
            {
                return;
            }
            const std::filesystem::path infoFile = std::filesystem::path(key).concat(".info");
            Lumen::UUID uuid = UUID_INVALID;
            Serialized::Type data;
            if (FileSystem::ReadAssetInfo(infoFile, uuid, &data))
            {
                RegisterSubAssets(key, infoFile, uuidIt->second, data);
            }
        }

        /// whether two paths have the same extension, the extension gives the type of an asset
        static bool SameExtension(const std::string &path, const std::string &otherPath)
        {
            return ToLower(std::filesystem::path(path).extension().generic_string()) ==
                ToLower(std::filesystem::path(otherPath).extension().generic_string());
        }

        /// registers every asset of a folder, an asset without an asset info file gets one
        void RescanFolder(const std::filesystem::path &path)
        {
            // one listing per folder, same as Scan
            const std::vector<FileSystem::FileEntry> entries = FileSystem::ListFiles(path);
            std::unordered_set<std::string> names;
            names.reserve(entries.size());
            for (const auto &entry : entries)
            {
                names.insert(entry.mName);
            }

            for (const auto &entry : entries)
            {
                if (IsInfoName(entry.mName))
                {
                    continue;
                }
                const std::string entryPath = Normalize(path / entry.mName);
                if (names.contains(entry.mName + ".info"))
                {
                    // nothing is read for an asset that is already registered, a package lists what it holds now
                    Register(entryPath);
                    SyncSubAssets(entryPath);
                }
                else
                {
                    // creates the asset info file, a file that is already gone again is not an error, the folder is still changing
                    GetAssetInfo(entryPath);
                }
                if (entry.mAttributes.mFlags.Has(FileSystem::Flag::Directory))
                {
                    RescanFolder(entryPath);
                }
            }
        }

        /// rebuilds what is known about the assets of a folder from the disk, used when the changes of the folder were lost
        void Rescan(const std::string &path)
        {
            const std::string folder = FileSystem::NormalizeDirPath(path).generic_string();
            auto inFolder = [&folder](const std::string &key) { return key.starts_with(folder); };

            // any source may have changed, loaded instances and cached infos are recreated on demand, pending changes are from before the loss
            std::erase_if(mLoaded, [&inFolder](const auto &entry) { return inFolder(entry.first); });
            std::erase_if(mAssetInfos, [&inFolder](const auto &entry) { return inFolder(entry.first); });
            std::erase_if(mAssetChangeMap, [&inFolder](const auto &entry) { return inFolder(entry.second.mName); });

            // the assets that are there are registered first, a moved asset then keeps its UUID and its Library entry
            RescanFolder(folder);

            // the assets that are gone
            std::vector<std::string> removed;
            for (const auto &[key, uuid] : mAssetUUIDs)
            {
                if (inFolder(key) && !SourceExists(key))
                {
                    removed.push_back(key);
                }
            }
            for (const std::string &key : removed)
            {
                Remove(key);
            }
        }

        /// process file changes
        void ProcessFileChanges(std::vector<FileSystem::FileChange> &&fileBatch)
        {
            auto nowTime = steady_clock::now();
            std::vector<AssetManager::AssetChange> assetBatch;

            // filter out the .info files that already have a base file in the same batch
            std::vector<FileSystem::FileChange> filteredBatch;
            for (auto &fileChange : fileBatch)
            {
                if (!IsInfoName(fileChange.mName))
                {
                    filteredBatch.push_back(std::move(fileChange));
                }
            }
            for (auto &fileChange : fileBatch)
            {
                if (IsInfoName(fileChange.mName))
                {
                    std::string baseName = fileChange.mName.substr(0, fileChange.mName.size() - 5);
                    if (std::find_if(filteredBatch.begin(), filteredBatch.end(),
                        [&baseName](const auto &change) { return change.mName == baseName; }) == filteredBatch.end())
                    {
                        filteredBatch.push_back(std::move(fileChange));
                    }
                }
            }

            for (auto &fileChange : filteredBatch)
            {
                // the rename of an asset info file that was made here
                if ((fileChange.mChange == FileSystem::Change::Renamed) && (mSkipChanges.erase(fileChange.mName) > 0))
                {
                    continue;
                }

                // the changes of a folder were lost, the editor rebuilds its view of the folder as well
                if (fileChange.mChange == FileSystem::Change::Rescan)
                {
                    Rescan(fileChange.mName);
                    assetBatch.push_back({ FileSystem::Change::Rescan, fileChange.mAttributes, fileChange.mName, "" });
                    continue;
                }

                // determine base and info file existence
                bool isBase = !IsInfoName(fileChange.mName);
                bool hasBase = false;
                bool hasInfo = false;
                if (isBase)
                {
                    hasBase = FileSystem::Exists(std::filesystem::path(fileChange.mName));
                    hasInfo = FileSystem::Exists(std::filesystem::path(fileChange.mName + ".info"));
                }
                else
                {
                    hasBase = FileSystem::Exists(std::filesystem::path(fileChange.mName.substr(0, fileChange.mName.size() - 5)));
                    hasInfo = FileSystem::Exists(std::filesystem::path(fileChange.mName));
                }

                // pre-process file change
                AssetManager::AssetChange assetChange;
                switch (fileChange.mChange)
                {
                case FileSystem::Change::Added:
                    if (isBase)
                    {
                        assetChange = { FileSystem::Change::Added, fileChange.mAttributes, fileChange.mName, "" };
                        if (hasInfo)
                        {
                            // a source written again by deleting it first (a revert by git) is added back with its asset info file, so with
                            // its UUID, what was loaded from the old file is out of date
                            assetBatch.push_back(assetChange);
                            Invalidate(assetChange.mName);
                            Register(assetChange.mName);
                            SyncSubAssets(assetChange.mName);
                        }
                        else
                        {
                            mAssetChangeMap.emplace(nowTime + InfoDelayTime, assetChange);
                        }
                    }
                    else
                    {
                        if (hasBase)
                        {
                            std::string name = fileChange.mName.substr(0, fileChange.mName.size() - 5);

                            // update last write time to the latest of the base and info file
                            FileSystem::FileAttributes attributes = FileSystem::GetAttributes(name);
                            attributes.mLastWrite =
                                attributes.mLastWrite > fileChange.mAttributes.mLastWrite ? attributes.mLastWrite : fileChange.mAttributes.mLastWrite;

                            assetBatch.push_back({ FileSystem::Change::Modified, attributes, name, "" });
                            Invalidate(name);
                            Register(name);
                            RefreshSubAssets(name);
                            SyncSubAssets(name);
                        }
                    }
                    break;
                case FileSystem::Change::Modified:
                    if (isBase)
                    {
                        if (hasInfo)
                        {
                            // the source changed, loaded instances and cached infos are out of date (the Library entry is detected as stale when used),
                            // a package may hold other sub-assets now
                            Invalidate(fileChange.mName);
                            SyncSubAssets(fileChange.mName);
                            assetBatch.push_back({ FileSystem::Change::Modified, fileChange.mAttributes, fileChange.mName, "" });
                        }
                        else
                        {
                            mAssetChangeMap.emplace(nowTime + InfoDelayTime, AssetManager::AssetChange
                                { FileSystem::Change::Added, fileChange.mAttributes, fileChange.mName, "" });
                        }
                    }
                    else
                    {
                        if (hasBase)
                        {
                            // the meta changed, the entries of the sub-assets of a package too, maybe
                            std::string name = fileChange.mName.substr(0, fileChange.mName.size() - 5);
                            Invalidate(name);
                            RefreshSubAssets(name);
                            SyncSubAssets(name);
                            assetBatch.push_back({ FileSystem::Change::Modified, fileChange.mAttributes, name, "" });
                        }
                    }
                    break;
                case FileSystem::Change::Renamed:
                    if (isBase)
                    {
                        if (hasInfo)
                        {
                            // the new name has its own asset info file, which decides the identity (a file saved under a temporary name and
                            // renamed over its source), whatever the old name had registered is gone
                            assetBatch.push_back({ FileSystem::Change::Renamed, fileChange.mAttributes, fileChange.mName, fileChange.mOldName });
                            Invalidate(fileChange.mOldName);
                            Invalidate(fileChange.mName);
                            Register(fileChange.mName);
                            Remove(fileChange.mOldName);
                            SyncSubAssets(fileChange.mName);
                        }
                        else
                        {
                            std::string name = fileChange.mName + ".info";
                            std::string oldName = fileChange.mOldName + ".info";
                            if (!FileSystem::Exists(oldName))
                            {
                                assetChange = { FileSystem::Change::Added, fileChange.mAttributes, fileChange.mName, "" };
                                mAssetChangeMap.emplace(nowTime + InfoDelayTime, assetChange);
                                Rename(fileChange.mOldName, fileChange.mName);
                            }
                            else if (SameExtension(fileChange.mOldName, fileChange.mName))
                            {
                                FileSystem::Rename(oldName, name);
                                assetBatch.push_back({ FileSystem::Change::Renamed, fileChange.mAttributes, fileChange.mName, fileChange.mOldName });
                                mSkipChanges[name] = nowTime + SkipChangeTime;
                                Rename(fileChange.mOldName, fileChange.mName);
                            }
                            else
                            {
                                // a rename to another extension is not the asset moving: a tool that saves by renaming first gives the source
                                // a backup name, the asset info file and the UUID stay for the source that comes back under the old name
                                assetBatch.push_back({ FileSystem::Change::Removed, fileChange.mAttributes, fileChange.mOldName, "" });
                                Invalidate(fileChange.mOldName);
                                assetChange = { FileSystem::Change::Added, fileChange.mAttributes, fileChange.mName, "" };
                                mAssetChangeMap.emplace(nowTime + InfoDelayTime, assetChange);
                            }
                        }
                    }
                    else
                    {
                        std::string name = fileChange.mName.substr(0, fileChange.mName.size() - 5);
                        std::string oldName = fileChange.mOldName.substr(0, fileChange.mOldName.size() - 5);
                        if (hasBase)
                        {
                            assetBatch.push_back({ FileSystem::Change::Renamed, fileChange.mAttributes, name, oldName });
                        }
                        else
                        {
                            if (FileSystem::Exists(oldName))
                            {
                                FileSystem::Rename(oldName, name);
                                assetBatch.push_back({ FileSystem::Change::Renamed, fileChange.mAttributes, name, oldName });
                                mSkipChanges[name] = nowTime + SkipChangeTime;
                            }
                            else
                            {
                                assetChange = { FileSystem::Change::Added, fileChange.mAttributes, name, "" };
                                mAssetChangeMap.emplace(nowTime + InfoDelayTime, assetChange);
                            }
                        }
                        Rename(oldName, name);
                    }
                    break;
                case FileSystem::Change::Removed:
                    if (isBase)
                    {
                        assetBatch.push_back({ FileSystem::Change::Removed, fileChange.mAttributes, fileChange.mName, "" });
                        Remove(fileChange.mName);
                    }
                    else
                    {
                        std::string name = fileChange.mName.substr(0, fileChange.mName.size() - 5);
                        if (hasBase)
                        {
                            assetBatch.push_back({ FileSystem::Change::Removed, fileChange.mAttributes, name, "" });
                            assetChange = { FileSystem::Change::Added, fileChange.mAttributes, name, "" };
                            if (hasInfo)
                            {
                                Lumen::DebugLog::Detail("Added file with infofile, {}, infofile already exists", assetChange.mName);
                                assetBatch.push_back(assetChange);
                            }
                            else
                            {
                                mAssetChangeMap.emplace(nowTime + InfoDelayTime, assetChange);
                            }
                        }
                        Remove(name);
                    }
                    break;
                }
            }

            // process delayed asset changes
            for (auto it = mAssetChangeMap.begin(); it != mAssetChangeMap.end(); )
            {
                auto &[processTime, assetChange] = *it;

                if (!FileSystem::Exists(assetChange.mName))
                {
                    // the file is gone again, the temporary or the backup file of a save
                    it = mAssetChangeMap.erase(it);
                }
                else if (FileSystem::Exists(assetChange.mName + ".info"))
                {
                    Lumen::DebugLog::Detail("Added file with infofile, {}, infofile late arrival", assetChange.mName);
                    assetBatch.push_back(assetChange);
                    it = mAssetChangeMap.erase(it);
                }
                else if (processTime <= nowTime)
                {
                    Lumen::DebugLog::Detail("Added file without infofile, {}, created infofile", assetChange.mName);
                    if (UpdateAssetInfo(assetChange.mName))
                    {
                        assetBatch.push_back(assetChange);
                    }
                    it = mAssetChangeMap.erase(it);
                }
                else
                {
                    ++it;
                }
            }

            // the holders of an asset that changed, moved or was added back (deleted and written again, keeping its asset info file) load it
            // again, the holders of the sub-assets of a package too
            for (const auto &assetChange : assetBatch)
            {
                if ((assetChange.mChange == FileSystem::Change::Modified) || (assetChange.mChange == FileSystem::Change::Added))
                {
                    NotifyReload(assetChange.mName, assetChange.mName);
                    for (const std::string &subKey : SubAssetsOf(Normalize(assetChange.mName)))
                    {
                        NotifyReload(subKey, subKey);
                    }
                }
                else if (assetChange.mChange == FileSystem::Change::Renamed)
                {
                    // a file renamed over a source (a save through a temporary file) replaces it, its holders load it again before the holders
                    // of the old name move to it
                    const std::string key = Normalize(assetChange.mName);
                    const std::string oldKey = Normalize(assetChange.mOldName);
                    NotifyReload(assetChange.mName, assetChange.mName);
                    for (const std::string &subKey : SubAssetsOf(key))
                    {
                        NotifyReload(subKey, subKey);
                    }
                    NotifyReload(assetChange.mOldName, assetChange.mName);
                    for (const std::string &subKey : SubAssetsOf(key))
                    {
                        NotifyReload(oldKey + subKey.substr(key.size()), subKey);
                    }
                }
            }

            // final processing of asset changes
            if (!assetBatch.empty())
            {
                if (auto engineLock = mEngine.lock())
                {
                    engineLock->ProcessAssetChanges(std::move(assetBatch));
                }
            }

            // a change that did not arrive in time is no longer waited for
            std::erase_if(mSkipChanges, [nowTime](const auto &entry) { return entry.second <= nowTime; });
        }
#else
        /// registers the asset infos stored in the Library entries, a FileInfo for each, including the ones of the builtin assets
        void ScanLibrary()
        {
            for (Lumen::UUID uuid : Library::Entries())
            {
                Serialized::Type entry;
                Serialized::Type infoData;
                if (!Library::Read(uuid, entry) ||
                    !Serialized::DeserializeValue(entry, true, Hidden::cAssetInfoToken, Hidden::cAssetInfoTokenPacked, infoData))
                {
                    Lumen::DebugLog::Warning("Library entry {} has no asset info, skipped", UUIDToString(uuid));
                    continue;
                }
                auto fileInfoExpected = FileInfo::Deserialize(infoData, true, [](FileInfo *ptr) { delete ptr; });
                if (!fileInfoExpected || (fileInfoExpected.Value()->UUID() != uuid))
                {
                    Lumen::DebugLog::Warning("Library entry {} has an unusable asset info, skipped", UUIDToString(uuid));
                    continue;
                }
                const std::string key = Normalize(fileInfoExpected.Value()->Path());
                if (mAssetUUIDs.contains(key) || mAssetPaths.contains(uuid))
                {
                    Lumen::DebugLog::Warning("Library entry {} duplicates the asset {}, skipped", UUIDToString(uuid), key);
                    continue;
                }
                PinInfo(key, fileInfoExpected.Value());
            }
        }
#endif

    private:
        /// drops the cache entry of an asset info that was destroyed, unless the key already maps to a newer info
        static void ForgetAssetInfo(const std::string &key);

        /// keeps an asset info alive for the lifetime of the asset manager, the builtin infos (editor) or the Library infos (game build)
        void PinInfo(const std::string &key, const AssetInfoPtr &assetInfo)
        {
            mAssetPaths[assetInfo->UUID()] = key;
            mAssetUUIDs[key] = assetInfo->UUID();
            mAssetInfos[key] = assetInfo;
            mPinnedInfos.push_back(assetInfo);
        }

        /// asset info of an asset, null for assets that do not exist
        AssetInfoPtr AssetInfoOf(const Asset &asset)
        {
            const std::string key = Normalize(asset.Path());

            // a pinned info has no source, a builtin asset (editor) or one a game build only has in the Library
            auto assetInfoIt = mAssetInfos.find(key);
            if (assetInfoIt != mAssetInfos.end())
            {
                if (auto ptr = assetInfoIt->second.lock())
                {
                    return ptr;
                }
            }

            if (!SourceExists(key))
            {
#ifdef EDITOR
                // no source, no asset (and no stray .info file for a path that was never an asset)
                return nullptr;
#else
                // a game build may ship the Library without the sources, the asset info alone identifies the entry
                if (!FileSystem::Exists(AssetPath::SourcePath(key).concat(".info")))
                {
                    return nullptr;
                }
#endif
            }
            auto assetInfoExpected = GetAssetInfo(key);
            if (!assetInfoExpected.HasValue())
            {
                DebugLog::Warning("Unable to acquire asset info for file: {}, error: {}", key, assetInfoExpected.Error());
                return nullptr;
            }
            return assetInfoExpected.Value();
        }

        /// gives an asset the UUID registered for its path, the only place (besides a Library load) that assigns UUIDs
        void AssignUUID(Asset &asset) const
        {
            auto uuidIt = mAssetUUIDs.find(Normalize(asset.Path()));
            if (uuidIt != mAssetUUIDs.end())
            {
                asset.SetUUID(uuidIt->second);
            }
        }

        /// drop expired instances when the cache has grown a lot, keeps the cost of the cache bounded without scanning on every load
        void PurgeLoaded()
        {
            if (mLoaded.size() < mPurgeThreshold)
            {
                return;
            }
            std::erase_if(mLoaded, [](const auto &entry) { return entry.second.expired(); });
            mPurgeThreshold = std::max<size_t>(64, mLoaded.size() * 2);
        }

        /// engine pointer
        EngineWeakPtr mEngine;

        /// asset factories
        std::multimap<float, AssetFactoryPtr, std::greater<float>> mAssetFactories;

        /// asset types by (lower case) extension
        std::unordered_map<std::string, HashType> mAssetTypes;

        /// extensions of the packages (lower case), source files that hold several assets
        std::unordered_set<std::string> mPackageExtensions;

        /// types of the registered sub-assets, by normalized path
        std::unordered_map<std::string, HashType> mSubAssetTypes;

        /// asset infos
        std::unordered_map<std::string, AssetInfoWeakPtr> mAssetInfos;

        /// shared assets that are still alive by normalized path
        std::unordered_map<std::string, AssetWeakPtr> mLoaded;

        /// size of mLoaded that triggers the next purge of expired entries
        size_t mPurgeThreshold = 64;

        /// asset info paths by UUID (normalized paths)
        std::unordered_map<Lumen::UUID, std::string> mAssetPaths;

        /// asset info uuids by normalized path
        std::unordered_map<std::string, Lumen::UUID> mAssetUUIDs;

        /// asset infos kept alive for the lifetime of the asset manager, the builtin infos (editor) or the Library infos (game build)
        std::vector<AssetInfoPtr> mPinnedInfos;

#ifdef EDITOR
        /// callbacks of the holders of assets, by subscription id
        std::map<Id::Type, ReloadSubscription::ReloadCallback> mReloadCallbacks;

        /// subscription id generator
        Id::Generator mReloadIds;

        /// renames of asset info files made here, by new name, with the time until which the change they cause is skipped
        std::unordered_map<std::string, steady_clock::time_point> mSkipChanges;

        /// file change mapFileChange
        std::multimap<steady_clock::time_point, AssetManager::AssetChange> mAssetChangeMap;

        /// whether the Library garbage was collected this session
        bool mGarbageCollected = false;
#endif
    };

    /// global asset manager implementation pointer
    static AssetManagerImplUniquePtr gAssetManagerImpl;

    /// drops the cache entry of an asset info that was destroyed
    void AssetManagerImpl::ForgetAssetInfo(const std::string &key)
    {
        // the asset manager may already be shut down
        if (!gAssetManagerImpl)
        {
            return;
        }
        auto &assetInfos = gAssetManagerImpl->mAssetInfos;
        auto assetInfoIt = assetInfos.find(key);
        if ((assetInfoIt != assetInfos.end()) && assetInfoIt->second.expired())
        {
            assetInfos.erase(assetInfoIt);
        }
    }
}

//==============================================================================================================================================================================

#ifdef EDITOR
/// subscribes the callback
ReloadSubscription::ReloadSubscription(ReloadCallback callback) :
    mId(Hidden::gAssetManagerImpl ? Hidden::gAssetManagerImpl->SubscribeReload(std::move(callback)) : Id::Invalid)
{}

/// unsubscribes the callback, the asset manager may already be shut down
ReloadSubscription::~ReloadSubscription()
{
    if (Hidden::gAssetManagerImpl)
    {
        Hidden::gAssetManagerImpl->UnsubscribeReload(mId);
    }
}
#endif

/// initialize asset manager namespace, also initializes the Library namespace
void Lumen::AssetManager::Initialize(const EngineWeakPtr &engine)
{
    L_ASSERT(!Hidden::gAssetManagerImpl);
    Library::Initialize("Library/");
    Hidden::gAssetManagerImpl = Hidden::AssetManagerImpl::MakeUniquePtr(engine);
}

/// shutdown asset manager namespace, also shuts down the Library namespace
void AssetManager::Shutdown()
{
    L_ASSERT(Hidden::gAssetManagerImpl);
    Hidden::gAssetManagerImpl.reset();
    Library::Shutdown();
}

/// register an asset factory
void AssetManager::RegisterFactory(const AssetFactoryPtr &assetFactory)
{
    Hidden::gAssetManagerImpl->RegisterFactory(assetFactory);
}

/// register the asset type stored in files with the given extension
void AssetManager::RegisterType(std::string_view extension, HashType type)
{
    Hidden::gAssetManagerImpl->RegisterType(extension, type);
}

/// register the extension of a package, a source file that holds several assets
void AssetManager::RegisterPackage(std::string_view extension)
{
    Hidden::gAssetManagerImpl->RegisterPackage(extension);
}

#ifdef EDITOR
/// register the asset info of a builtin asset
void AssetManager::RegisterBuiltin(const AssetInfoPtr &assetInfo)
{
    Hidden::gAssetManagerImpl->RegisterBuiltin(assetInfo);
}
#endif

/// scan assets
void AssetManager::Scan()
{
    Hidden::gAssetManagerImpl->ScanAll();
}

/// create or get cached assetinfo
Expected<AssetInfoPtr> AssetManager::GetAssetInfo(const std::filesystem::path &path)
{
    return Hidden::gAssetManagerImpl->GetAssetInfo(path);
}

/// load asset
Expected<AssetPtr> AssetManager::Load(HashType type, const std::filesystem::path &path)
{
    return Hidden::gAssetManagerImpl->Load(type, path);
}

/// load asset from asset info
Expected<AssetPtr> AssetManager::Load(const AssetInfoPtr &assetInfo)
{
    return Hidden::gAssetManagerImpl->Load(assetInfo);
}

/// serialize a reference to an asset, its UUID, 8 bytes in packed data and its string otherwise
bool AssetManager::SerializeReference(Serialized::Type &out, bool packed, const Asset &asset)
{
    const UUID uuid = asset.GetUUID();
    if (uuid == UUID_INVALID)
    {
        DebugLog::Error("Unable to reference asset {}, it has no UUID", asset.Path().generic_string());
        return false;
    }
    if (packed)
    {
        const byte *ptr = reinterpret_cast<const byte *>(&uuid);
        out = Serialized::Type::binary({ ptr, ptr + sizeof(uuid) });
    }
    else
    {
        out = UUIDToString(uuid);
    }
    return true;
}

/// load the asset of a serialized reference, the one that has the UUID
Expected<AssetPtr> AssetManager::LoadReference(HashType type, const Serialized::Type &in, bool packed)
{
    return Hidden::gAssetManagerImpl->LoadReference(type, in, packed);
}

/// load asset from its Library when there is no valid entry
bool AssetManager::LoadFromLibrary(Asset &asset)
{
    return Hidden::gAssetManagerImpl->LoadFromLibrary(asset);
}

/// load the state of an asset: its Library entry while it is up to date, else its source (Asset::Load), which writes the entry again
bool AssetManager::LoadAsset(Asset &asset)
{
    return Hidden::gAssetManagerImpl->LoadAsset(asset);
}

/// make an asset from a source in our own format, read and deserialized
bool AssetManager::DeserializeSource(Asset &asset)
{
    return Hidden::gAssetManagerImpl->DeserializeSource(asset);
}

/// write the Library entry of an asset
bool AssetManager::UpdateLibrary(const Asset &asset)
{
    return Hidden::gAssetManagerImpl->UpdateLibrary(asset);
}

#ifdef EDITOR
/// whether two paths name the same asset
bool AssetManager::SamePath(const std::filesystem::path &path, const std::filesystem::path &otherPath)
{
    return Hidden::Normalize(path) == Hidden::Normalize(otherPath);
}

/// get the type of the asset of a path
Hash AssetManager::GetAssetType(const std::filesystem::path &path)
{
    return Hidden::gAssetManagerImpl->GetAssetType(path);
}

/// list the paths of the known assets of a type
std::vector<std::string> AssetManager::ListAssets(Hash type)
{
    return Hidden::gAssetManagerImpl->ListAssets(type);
}

/// whether a path is the path of a package
bool AssetManager::IsPackage(const std::filesystem::path &path)
{
    return Hidden::gAssetManagerImpl->IsPackage(Hidden::Normalize(path));
}

/// list the paths of the sub-assets of a package
std::vector<std::string> AssetManager::ListSubAssets(const std::filesystem::path &path)
{
    return Hidden::gAssetManagerImpl->SubAssetsOf(Hidden::Normalize(path));
}

/// process file changes
void AssetManager::ProcessFileChanges(std::vector<FileSystem::FileChange> &&fileBatch)
{
    L_ASSERT(Hidden::gAssetManagerImpl);
    Hidden::gAssetManagerImpl->ProcessFileChanges(std::move(fileBatch));
}
#endif
