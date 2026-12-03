//==============================================================================================================================================================================
/// \file
/// \brief     AssetInfo interface
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================
#pragma once

#include "lUUID.h"
#include "lHash.h"
#include "lSerializedData.h"

/// \cond
#include <filesystem>
/// \endcond

/// Lumen namespace
namespace Lumen
{
    CLASS_PTR_DEF(AssetInfo);
    CLASS_WEAK_PTR_DEF(AssetInfo);

    /// AssetInfo class
    class AssetInfo
    {
        CLASS_NO_COPY_MOVE(AssetInfo);

    public:
        /// virtual destructor
        virtual ~AssetInfo() = default;

        /// get path
        [[nodiscard]] virtual const std::filesystem::path &Path() const = 0;

        /// get UUID
        [[nodiscard]] virtual Lumen::UUID UUID() const = 0;

        /// get the asset type
        [[nodiscard]] virtual HashType Type() const = 0;

        /// whether the asset is a builtin asset, its UUID is in the reserved builtin range
        [[nodiscard]] bool Builtin() const { return UUIDIsBuiltin(UUID()); }

        /// get the meta, the settings of the importer of the asset, an object: the content of the .info file of a source, or a stub in code for a builtin asset
        [[nodiscard]] virtual const Serialized::Type &Meta() const
        {
            static const Serialized::Type empty = Serialized::Type::object();
            return empty;
        }

        /// stamp of what the asset is made from, its Library entry stores it and is up to date while the stamp is the same: by default the last
        /// write time and the size of the source file (the package of a sub-asset, so its sub-assets are out of date with it), null when the
        /// source is no file
        [[nodiscard]] virtual Serialized::Type SourceStamp() const;

        /// stamp of a source file, its last write time and its size, null when it is no file
        [[nodiscard]] static Serialized::Type FileStamp(const std::filesystem::path &path);

        /// serialize the asset info, it is stored in the Library entry of the asset, next to the asset itself
        void Serialize(Serialized::Type &out, bool packed) const;

        /// deserialize the fields of a serialized asset info, false when one is missing
        [[nodiscard]] static bool Deserialize(const Serialized::Type &in, bool packed, Lumen::UUID &uuid, std::filesystem::path &path, Hash &type);

    protected:
        /// default constructor
        explicit AssetInfo() = default;
    };
}
