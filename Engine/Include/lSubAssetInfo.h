//==============================================================================================================================================================================
/// \file
/// \brief     SubAssetInfo interface
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================
#pragma once

#include "lAssetInfo.h"

/// \cond
#include <functional>
/// \endcond

/// Lumen namespace
namespace Lumen
{
    CLASS_PTR_DEF(SubAssetInfo);

    /// SubAssetInfo class, the asset info of an asset inside a package (a source file that holds several assets), made from its entry in the
    /// .info file of the package
    class SubAssetInfo : public AssetInfo
    {
        CLASS_NO_DEFAULT_CTOR(SubAssetInfo);
        CLASS_NO_COPY_MOVE(SubAssetInfo);

    public:
        /// custom deleter type
        using Deleter = std::function<void(SubAssetInfo *)>;

        /// destructor
        ~SubAssetInfo() override = default;

        /// creates a smart pointer version of the SubAssetInfo, the meta is the entry of the sub-asset with the importer settings of its package
        /// under its own (custom deletion)
        static SubAssetInfoPtr MakePtr(const std::filesystem::path &path, Lumen::UUID uuid, HashType type, Serialized::Type meta, Deleter deleter);

        /// merge the meta of a sub-asset with the one of its package: the entry of the sub-asset, whose importer settings are the ones of the
        /// package with its own over them (a Scale of the package applies to each of its meshes)
        [[nodiscard]] static Serialized::Type MergeMeta(const Serialized::Type &packageMeta, const Serialized::Type &entry);

        /// get path, the path of the package, a '|' and the key of the sub-asset
        [[nodiscard]] const std::filesystem::path &Path() const override { return mPath; }

        /// get UUID
        [[nodiscard]] Lumen::UUID UUID() const override { return mUUID; }

        /// get the asset type
        [[nodiscard]] HashType Type() const override { return mType; }

        /// get the meta, the entry of the sub-asset with the importer settings of its package under its own
        [[nodiscard]] const Serialized::Type &Meta() const override { return mMeta; }

    private:
        /// constructs a sub-asset info
        explicit SubAssetInfo(const std::filesystem::path &path, Lumen::UUID uuid, HashType type, Serialized::Type meta) :
            mPath(path), mUUID(uuid), mType(type), mMeta(std::move(meta)) {}

        /// path
        const std::filesystem::path mPath;

        /// UUID
        const Lumen::UUID mUUID;

        /// asset type
        const HashType mType;

        /// meta
        const Serialized::Type mMeta;
    };
}
