//==============================================================================================================================================================================
/// \file
/// \brief     AssetInfo
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================

#include "lAssetInfo.h"
#include "lFileSystem.h"
#include "lAssetPath.h"

using namespace Lumen;

/// Lumen Hidden namespace
namespace Lumen::Hidden
{
    /// UUID token
    const std::string cUUIDToken = std::string("UUID");

    /// UUID token packed
    const Hash cUUIDTokenPacked = Serialized::PackToken(cUUIDToken);

    /// type token
    const std::string cTypeToken = std::string("Type");

    /// type token packed
    const Hash cTypeTokenPacked = Serialized::PackToken(cTypeToken);

    /// path token
    const std::string cPathToken = std::string("Path");

    /// path token packed
    const Hash cPathTokenPacked = Serialized::PackToken(cPathToken);
}

/// stamp of what the asset is made from, the last write time (100 ns ticks) and the size of the source file, null when the source is no file
Serialized::Type AssetInfo::SourceStamp() const
{
    return FileStamp(AssetPath::SourcePath(Path()));
}

/// stamp of a source file, the last write time (100 ns ticks) and the size of the file, null when it is no file
Serialized::Type AssetInfo::FileStamp(const std::filesystem::path &path)
{
    const FileSystem::FileAttributes source = FileSystem::GetAttributes(path);
    if (!source.mFlags.Has(FileSystem::Flag::File))
    {
        return Serialized::Type();
    }
    // both unsigned, a stamp read back from the packed entry compares equal to one made now
    return Serialized::Type::array({ static_cast<uint64_t>(source.mLastWrite.time_since_epoch().count()), static_cast<uint64_t>(source.mSize) });
}

/// serialize the asset info
void AssetInfo::Serialize(Serialized::Type &out, bool packed) const
{
    out = packed ? Serialized::Type::array() : Serialized::Type::object();
    Serialized::SerializeUUID(out, packed, Hidden::cUUIDToken, Hidden::cUUIDTokenPacked, UUID());
    Serialized::SerializeValue(out, packed, Hidden::cPathToken, Hidden::cPathTokenPacked, Path().generic_string());
    Serialized::SerializeValue(out, packed, Hidden::cTypeToken, Hidden::cTypeTokenPacked, static_cast<Hash>(Type()));
}

/// deserialize the fields of a serialized asset info
bool AssetInfo::Deserialize(const Serialized::Type &in, bool packed, Lumen::UUID &uuid, std::filesystem::path &path, Hash &type)
{
    Lumen::UUID inUUID = UUID_INVALID;
    Serialized::Type inPath = {};
    Serialized::Type inType = {};
    if (!Serialized::DeserializeUUID(in, packed, Hidden::cUUIDToken, Hidden::cUUIDTokenPacked, inUUID) || (inUUID == UUID_INVALID) ||
        !Serialized::DeserializeValue(in, packed, Hidden::cPathToken, Hidden::cPathTokenPacked, inPath) || !inPath.is_string() ||
        !Serialized::DeserializeValue(in, packed, Hidden::cTypeToken, Hidden::cTypeTokenPacked, inType) || !inType.is_number_unsigned())
    {
        return false;
    }
    uuid = inUUID;
    path = inPath.get<std::string>();
    type = inType.get<Hash>();
    return true;
}
