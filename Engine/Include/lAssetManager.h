//==============================================================================================================================================================================
/// \file
/// \brief     asset manager interface
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================
#pragma once

#include "lDefs.h"
#include "lExpected.h"
#include "lAsset.h"
#include "lFileSystem.h"
#include "lAssetInfo.h"
#include "lId.h"

/// \cond
#include <functional>
/// \endcond

/// Lumen namespace
namespace Lumen
{
    CLASS_WEAK_PTR_DEF(Engine);
    CLASS_PTR_DEF(AssetFactory);

    /// AssetFactory class
    class AssetFactory
    {
        CLASS_NO_DEFAULT_CTOR(AssetFactory);
        CLASS_NO_COPY_MOVE(AssetFactory);

    public:
        /// constructs an assets factory implementation with priority
        explicit AssetFactory(float priority) : mPriority(priority) {}

        /// gets priority
        [[nodiscard]] float Priority() const noexcept { return mPriority; }

        /// check if asset exists
        [[nodiscard]] virtual bool Exists(const std::filesystem::path &path) const = 0;

        /// load asset
        [[nodiscard]] virtual Expected<AssetPtr> Load(EngineWeakPtr &engine, HashType type, const std::filesystem::path &path) const = 0;

    private:
        /// priority
        float mPriority;
    };

#ifdef EDITOR
    /// ReloadSubscription class, a holder of assets keeps one to be told when to load them again, for as long as it lives
    class ReloadSubscription
    {
        CLASS_NO_DEFAULT_CTOR(ReloadSubscription);
        CLASS_NO_COPY_MOVE(ReloadSubscription);

    public:
        /// called when the source of an asset changed or moved, with the path it had and the path to load it from now
        using ReloadCallback = std::function<void(const std::string &oldPath, const std::string &path)>;

        /// subscribes the callback
        explicit ReloadSubscription(ReloadCallback callback);

        /// unsubscribes the callback
        ~ReloadSubscription();

    private:
        /// id of the subscription
        Id::Type mId;
    };
#endif

    /// AssetManager namespace
    namespace AssetManager
    {
        /// initialize asset manager namespace, also initializes the Library namespace
        void Initialize(const EngineWeakPtr &engine);

        /// shutdown asset manager namespace, also shuts down the Library namespace
        void Shutdown();

        /// register an asset factory
        void RegisterFactory(const AssetFactoryPtr &assetFactory);

        /// register the asset type stored in files with the given extension
        void RegisterType(std::string_view extension, HashType type);

        /// scan assets
        void Scan();

        /// create or get assetinfo
        Expected<AssetInfoPtr> GetAssetInfo(const std::filesystem::path &path);

        /// load asset
        Expected<AssetPtr> Load(HashType type, const std::filesystem::path &path);

        /// load asset from asset info
        Expected<AssetPtr> Load(const AssetInfoPtr &assetInfo);

        /// serialize a reference to an asset, its UUID, which stays with the asset when it is renamed or moved, returns false for an asset without a UUID
        [[nodiscard]] bool SerializeReference(Serialized::Type &out, bool packed, const Asset &asset);

        /// load the asset of a serialized reference, the one that has the UUID, anything else than a UUID is not a reference
        Expected<AssetPtr> LoadReference(HashType type, const Serialized::Type &in, bool packed);

        /// load asset from its Library when there is no valid entry
        bool LoadFromLibrary(Asset &asset);

        /// load the state of an asset, library first, then the source
        bool LoadSerialized(Asset &asset);

        /// write the Library entry of an asset
        bool UpdateLibrary(const Asset &asset);

#ifdef EDITOR
        /// custom Importer type
        using Importer = std::function<bool(const AssetInfoPtr &assetInfo)>;

        /// register the asset info of a builtin asset (procedural, no source in a file system), defined in code, its UUID is in the reserved builtin range
        void RegisterBuiltin(const AssetInfoPtr &assetInfo);

        /// whether two paths name the same asset
        [[nodiscard]] bool SamePath(const std::filesystem::path &path, const std::filesystem::path &otherPath);

        /// register an importer for a specific asset extension
        void RegisterImporter(std::string_view extension, Importer importer);

        /// import asset
        bool Import(const AssetInfoPtr &assetInfo);

        /// get the type of the asset of a path, the one of its extension or the one of the builtin asset it names, HASH_INVALID when it has none
        [[nodiscard]] Hash GetAssetType(const std::filesystem::path &path);

        /// list the paths of the known assets of a type, the builtin ones too, sorted
        [[nodiscard]] std::vector<std::string> ListAssets(Hash type);

        /// AssetChange struct
        struct AssetChange
        {
            /// change
            FileSystem::Change mChange;

            /// attributes
            FileSystem::FileAttributes mAttributes;

            /// name
            std::string mName;

            /// old name
            std::string mOldName;
        };

        /// process file changes
        void ProcessFileChanges(std::vector<FileSystem::FileChange> &&fileBatch);
#endif
    };
}
