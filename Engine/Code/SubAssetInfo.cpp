//==============================================================================================================================================================================
/// \file
/// \brief     SubAssetInfo
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================

#include "lSubAssetInfo.h"

using namespace Lumen;

/// key of the importer settings in a meta, the same one the importers read (Importer::cImportKey, which only exists in editor builds)
static constexpr const char *cImportSettingsKey = "Import";

/// SubAssetInfo::Impl class, what identifies the sub-asset
class SubAssetInfo::Impl
{
    CLASS_NO_COPY_MOVE(Impl);
    CLASS_PTR_UNIQUEMAKER(Impl);
    friend class SubAssetInfo;

public:
    /// constructs the identity of a sub-asset
    explicit Impl(const std::filesystem::path &path, Lumen::UUID uuid, HashType type, Serialized::Type meta) :
        mPath(path), mUUID(uuid), mType(type), mMeta(std::move(meta)) {}

private:
    /// path
    const std::filesystem::path mPath;

    /// UUID
    const Lumen::UUID mUUID;

    /// asset type
    const HashType mType;

    /// meta
    const Serialized::Type mMeta;
};

/// constructs a sub-asset info
SubAssetInfo::SubAssetInfo(const std::filesystem::path &path, Lumen::UUID uuid, HashType type, Serialized::Type meta) :
    mImpl(Impl::MakeUniquePtr(path, uuid, type, std::move(meta))) {}

/// destroys sub-asset info
SubAssetInfo::~SubAssetInfo() = default;

/// creates a smart pointer version of the SubAssetInfo (custom deletion)
SubAssetInfoPtr SubAssetInfo::MakePtr(const std::filesystem::path &path, Lumen::UUID uuid, HashType type, Serialized::Type meta, Deleter deleter)
{
    return SubAssetInfoPtr(new SubAssetInfo(path, uuid, type, std::move(meta)), std::move(deleter));
}

/// get path, the path of the package, a '|' and the key of the sub-asset
const std::filesystem::path &SubAssetInfo::Path() const
{
    return mImpl->mPath;
}

/// get UUID
Lumen::UUID SubAssetInfo::UUID() const
{
    return mImpl->mUUID;
}

/// get the asset type
HashType SubAssetInfo::Type() const
{
    return mImpl->mType;
}

/// get the meta, the entry of the sub-asset with the importer settings of its package under its own
const Serialized::Type &SubAssetInfo::Meta() const
{
    return mImpl->mMeta;
}

/// merge the meta of a sub-asset with the one of its package, the importer settings of the package with the ones of the sub-asset over them
Serialized::Type SubAssetInfo::MergeMeta(const Serialized::Type &packageMeta, const Serialized::Type &entry)
{
    Serialized::Type meta = entry.is_object() ? entry : Serialized::Type::object();
    Serialized::Type settings = Serialized::Type::object();
    if (packageMeta.is_object())
    {
        auto packageIt = packageMeta.find(cImportSettingsKey);
        if ((packageIt != packageMeta.end()) && packageIt->is_object())
        {
            settings = *packageIt;
        }
    }
    auto ownIt = meta.find(cImportSettingsKey);
    if ((ownIt != meta.end()) && ownIt->is_object())
    {
        settings.update(*ownIt);
    }
    meta[cImportSettingsKey] = std::move(settings);
    return meta;
}
