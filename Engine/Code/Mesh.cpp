//==============================================================================================================================================================================
/// \file
/// \brief     Mesh
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================

#include "lMesh.h"
#include "lStringMap.h"
#include "lEngine.h"
#include "lAssetManager.h"
#include "lMeshImporter.h"
#include "lDebugLog.h"

/// \cond
#include <cstring>
#include <type_traits>
/// \endcond

using namespace Lumen;

/// Lumen Hidden namespace
namespace Lumen::Hidden
{
    /// name token
    const std::string cNameToken = std::string("Name");

    /// name token packed
    const Hash cNameTokenPacked = Serialized::PackToken(cNameToken);

    /// positions token, the positions of the vertices of a mesh, required
    const std::string cPositionsToken = std::string("Positions");

    /// positions token packed
    const Hash cPositionsTokenPacked = Serialized::PackToken(cPositionsToken);

    /// normals token, the normals of the vertices of a mesh, when it has them
    const std::string cNormalsToken = std::string("Normals");

    /// normals token packed
    const Hash cNormalsTokenPacked = Serialized::PackToken(cNormalsToken);

    /// tangents token, the tangents of the vertices of a mesh, when it has them
    const std::string cTangentsToken = std::string("Tangents");

    /// tangents token packed
    const Hash cTangentsTokenPacked = Serialized::PackToken(cTangentsToken);

    /// colors token, the colors of the vertices of a mesh, when it has them
    const std::string cColorsToken = std::string("Colors");

    /// colors token packed
    const Hash cColorsTokenPacked = Serialized::PackToken(cColorsToken);

    /// first texture coordinates token, of the vertices of a mesh, when it has them
    const std::string cUV0Token = std::string("UV0");

    /// first texture coordinates token packed
    const Hash cUV0TokenPacked = Serialized::PackToken(cUV0Token);

    /// second texture coordinates token, of the vertices of a mesh, when it has them
    const std::string cUV1Token = std::string("UV1");

    /// second texture coordinates token packed
    const Hash cUV1TokenPacked = Serialized::PackToken(cUV1Token);

    /// indices token, the indices of the triangles of a mesh
    const std::string cIndicesToken = std::string("Indices");

    /// indices token packed
    const Hash cIndicesTokenPacked = Serialized::PackToken(cIndicesToken);

    /// sub-meshes token, the index ranges of a mesh, each with its IndexStart, IndexCount, Name and Material
    const std::string cSubMeshesToken = std::string("SubMeshes");

    /// sub-meshes token packed
    const Hash cSubMeshesTokenPacked = Serialized::PackToken(cSubMeshesToken);

    /// index start token, the first index of a sub-mesh
    const std::string cIndexStartToken = std::string("IndexStart");

    /// index start token packed
    const Hash cIndexStartTokenPacked = Serialized::PackToken(cIndexStartToken);

    /// index count token, the number of indices of a sub-mesh
    const std::string cIndexCountToken = std::string("IndexCount");

    /// index count token packed
    const Hash cIndexCountTokenPacked = Serialized::PackToken(cIndexCountToken);

    /// material token, the key of the material of a sub-mesh in the package of its mesh
    const std::string cMaterialToken = std::string("Material");

    /// material token packed
    const Hash cMaterialTokenPacked = Serialized::PackToken(cMaterialToken);

    /// write a channel as its bytes, nothing when the mesh does not have it
    template<typename T>
    void SerializeChannel(Serialized::Type &out, bool packed, const std::string &token, Hash tokenPacked, const std::vector<T> &values)
    {
        if (!values.empty())
        {
            const byte *bytes = reinterpret_cast<const byte *>(values.data());
            Serialized::SerializeValue(out, packed, token, tokenPacked, Serialized::Type::binary(std::vector<byte>(bytes, bytes + values.size() * sizeof(T))));
        }
    }

    /// read a channel from its bytes, empty when it is missing, throws when it is not binary or has not one value per vertex (any number for the positions,
    /// whose count is zero)
    template<typename T>
    void DeserializeChannel(const Serialized::Type &in, bool packed, const std::string &token, Hash tokenPacked, size_t count, std::vector<T> &values)
    {
        values.clear();
        Serialized::Type channel;
        if (!Serialized::DeserializeValue(in, packed, token, tokenPacked, channel))
        {
            return;
        }
        if (!channel.is_binary())
        {
            throw std::runtime_error(std::format("mesh {} are invalid", token));
        }
        const std::vector<byte> &bytes = channel.get_binary();
        if (((bytes.size() % sizeof(T)) != 0) || ((count != 0) && (bytes.size() != count * sizeof(T))))
        {
            throw std::runtime_error(std::format("mesh {} have the wrong size", token));
        }
        values.resize(bytes.size() / sizeof(T));
        std::memcpy(values.data(), bytes.data(), bytes.size());
    }
}

// the channels are serialized as their bytes, packed floats
static_assert(std::is_trivially_copyable_v<Math::Vector2> && (sizeof(Math::Vector2) == 2 * sizeof(float)), "Math::Vector2 must be two packed floats");
static_assert(std::is_trivially_copyable_v<Math::Vector3> && (sizeof(Math::Vector3) == 3 * sizeof(float)), "Math::Vector3 must be three packed floats");
static_assert(std::is_trivially_copyable_v<Math::Vector4> && (sizeof(Math::Vector4) == 4 * sizeof(float)), "Math::Vector4 must be four packed floats");

/// Mesh::Impl class
class Mesh::Impl
{
    CLASS_NO_DEFAULT_CTOR(Impl);
    CLASS_NO_COPY_MOVE(Impl);
    CLASS_PTR_UNIQUEMAKER(Impl);
    friend class Mesh;

public:
    /// constructs a mesh
    explicit Impl(Mesh &owner, const EngineWeakPtr &engine) : mOwner(owner), mEngine(engine), mMeshId(Id::Invalid) {}

    /// destructor
    ~Impl() { Release(); }

    /// register mesh name / path
    static void Register(std::string_view name, std::string_view path)
    {
        // register asset
        mAssetPaths.insert_or_assign(std::string(name), path);
    }

    /// find mesh path from name
    static Expected<std::string_view> Find(std::string_view name)
    {
        // find asset
        auto it = mAssetPaths.find(name);
        if (it != mAssetPaths.end())
        {
            return it->second;
        }

        // none found
        return Expected<std::string_view>::Unexpected(std::format("Mesh path for '{}' not found", name));
    }

    /// serialize the geometry, throws when the mesh has none
    void Serialize(Serialized::Type &out, bool packed) const
    {
        if (mData.mPositions.empty())
        {
            throw std::runtime_error("mesh has no geometry");
        }
        const byte *indices = reinterpret_cast<const byte *>(mData.mIndices.data());
        out = packed ? Serialized::Type::array() : Serialized::Type::object();

        // a channel each, only the ones the mesh has
        Hidden::SerializeChannel(out, packed, Hidden::cPositionsToken, Hidden::cPositionsTokenPacked, mData.mPositions);
        Hidden::SerializeChannel(out, packed, Hidden::cNormalsToken, Hidden::cNormalsTokenPacked, mData.mNormals);
        Hidden::SerializeChannel(out, packed, Hidden::cTangentsToken, Hidden::cTangentsTokenPacked, mData.mTangents);
        Hidden::SerializeChannel(out, packed, Hidden::cColorsToken, Hidden::cColorsTokenPacked, mData.mColors);
        Hidden::SerializeChannel(out, packed, Hidden::cUV0Token, Hidden::cUV0TokenPacked, mData.mUV0);
        Hidden::SerializeChannel(out, packed, Hidden::cUV1Token, Hidden::cUV1TokenPacked, mData.mUV1);
        Serialized::SerializeValue(out, packed, Hidden::cIndicesToken, Hidden::cIndicesTokenPacked,
            Serialized::Type::binary(std::vector<byte>(indices, indices + mData.mIndices.size() * sizeof(uint32_t))));

        // the parts, a mesh of one part has none
        if (!mData.mSubMeshes.empty())
        {
            Serialized::Type subMeshes = Serialized::Type::array();
            for (const SubMesh &subMesh : mData.mSubMeshes)
            {
                // the name and the material only when the sub-mesh has them
                Serialized::Type part = packed ? Serialized::Type::array() : Serialized::Type::object();
                Serialized::SerializeValue(part, packed, Hidden::cIndexStartToken, Hidden::cIndexStartTokenPacked, subMesh.mIndexStart);
                Serialized::SerializeValue(part, packed, Hidden::cIndexCountToken, Hidden::cIndexCountTokenPacked, subMesh.mIndexCount);
                if (!subMesh.mName.empty())
                {
                    Serialized::SerializeValue(part, packed, Hidden::cNameToken, Hidden::cNameTokenPacked, subMesh.mName);
                }
                if (!subMesh.mMaterial.empty())
                {
                    Serialized::SerializeValue(part, packed, Hidden::cMaterialToken, Hidden::cMaterialTokenPacked, subMesh.mMaterial);
                }
                subMeshes.push_back(std::move(part));
            }
            Serialized::SerializeValue(out, packed, Hidden::cSubMeshesToken, Hidden::cSubMeshesTokenPacked, subMeshes);
        }
    }

    /// deserialize the geometry and push it, throws on bad data
    void Deserialize(const Serialized::Type &in, bool packed)
    {
        // the positions are required, the other channels have one value per position when they are there
        Data data;
        Hidden::DeserializeChannel(in, packed, Hidden::cPositionsToken, Hidden::cPositionsTokenPacked, 0, data.mPositions);
        if (data.mPositions.empty())
        {
            throw std::runtime_error("mesh has no positions");
        }
        const size_t count = data.mPositions.size();
        Hidden::DeserializeChannel(in, packed, Hidden::cNormalsToken, Hidden::cNormalsTokenPacked, count, data.mNormals);
        Hidden::DeserializeChannel(in, packed, Hidden::cTangentsToken, Hidden::cTangentsTokenPacked, count, data.mTangents);
        Hidden::DeserializeChannel(in, packed, Hidden::cColorsToken, Hidden::cColorsTokenPacked, count, data.mColors);
        Hidden::DeserializeChannel(in, packed, Hidden::cUV0Token, Hidden::cUV0TokenPacked, count, data.mUV0);
        Hidden::DeserializeChannel(in, packed, Hidden::cUV1Token, Hidden::cUV1TokenPacked, count, data.mUV1);

        Serialized::Type indices;
        if (!Serialized::DeserializeValue(in, packed, Hidden::cIndicesToken, Hidden::cIndicesTokenPacked, indices))
        {
            throw std::runtime_error("mesh data is incomplete");
        }
        if (!indices.is_binary())
        {
            throw std::runtime_error("mesh data is invalid");
        }
        const std::vector<byte> &indexBytes = indices.get_binary();
        if ((indexBytes.size() % (3 * sizeof(uint32_t))) != 0)
        {
            throw std::runtime_error("mesh data has the wrong size");
        }
        data.mIndices.resize(indexBytes.size() / sizeof(uint32_t));
        std::memcpy(data.mIndices.data(), indexBytes.data(), indexBytes.size());
        for (uint32_t index : data.mIndices)
        {
            if (index >= count)
            {
                throw std::runtime_error("mesh index is past the last vertex");
            }
        }

        // the parts, each with its IndexStart and IndexCount, a Name and a Material when it has them
        Serialized::Type subMeshes;
        if (Serialized::DeserializeValue(in, packed, Hidden::cSubMeshesToken, Hidden::cSubMeshesTokenPacked, subMeshes))
        {
            if (!subMeshes.is_array())
            {
                throw std::runtime_error("mesh sub-meshes are invalid");
            }
            for (const Serialized::Type &part : subMeshes)
            {
                // the range is required, the name and the material are empty when missing, a field of the wrong type is an error
                Serialized::Type start;
                Serialized::Type count;
                Serialized::Type name = "";
                Serialized::Type material = "";
                if (!Serialized::DeserializeValue(part, packed, Hidden::cIndexStartToken, Hidden::cIndexStartTokenPacked, start) ||
                    !Serialized::DeserializeValue(part, packed, Hidden::cIndexCountToken, Hidden::cIndexCountTokenPacked, count))
                {
                    throw std::runtime_error("mesh sub-mesh has no index range");
                }
                Serialized::DeserializeValue(part, packed, Hidden::cNameToken, Hidden::cNameTokenPacked, name);
                Serialized::DeserializeValue(part, packed, Hidden::cMaterialToken, Hidden::cMaterialTokenPacked, material);
                if (!start.is_number_unsigned() || !count.is_number_unsigned() || !name.is_string() || !material.is_string())
                {
                    throw std::runtime_error("mesh sub-mesh is invalid");
                }
                data.mSubMeshes.push_back({ start.get<uint32_t>(), count.get<uint32_t>(), name.get<std::string>(), material.get<std::string>() });
            }
        }

        PushMeshData(std::move(data));
    }

#ifdef EDITOR
    /// stamp an import of the mesh would have now, from its importer and the meta of its asset info
    Hash ImportStamp() const
    {
        auto assetInfoExpected = AssetManager::GetAssetInfo(mOwner.Path());
        return assetInfoExpected ? MeshImporter::Stamp(mOwner.Path(), assetInfoExpected.Value()->Meta()) : HASH_INVALID;
    }
#endif

    /// save a mesh, a mesh has no source to write
    bool Save() const { return true; }

    /// load a mesh, it imports the source with the importer of its path and the meta of its asset info
    bool Load()
    {
#ifdef EDITOR
        const std::filesystem::path &path = mOwner.Path();
        auto assetInfoExpected = AssetManager::GetAssetInfo(path);
        if (!assetInfoExpected)
        {
            Lumen::DebugLog::Error("Unable to import mesh {}, {}", path.generic_string(), assetInfoExpected.Error());
            return false;
        }
        const Serialized::Type &meta = assetInfoExpected.Value()->Meta();
        auto dataExpected = MeshImporter::Import(path, meta);
        if (!dataExpected)
        {
            Lumen::DebugLog::Error("Unable to import mesh {}, {}", path.generic_string(), dataExpected.Error());
            return false;
        }
        try
        {
            PushMeshData(std::move(dataExpected.Value()));
        }
        catch (const std::exception &e)
        {
            Lumen::DebugLog::Error("Unable to import mesh {}, {}", path.generic_string(), e.what());
            return false;
        }
        return true;
#else
        // a game build never imports, a mesh comes from its Library entry
        return false;
#endif
    }

    /// release a mesh
    void Release()
    {
        if (Id::Invalid != mMeshId)
        {
            Id::Type meshId = mMeshId;
            mMeshId = Id::Invalid;
            if (auto engineLock = mEngine.lock())
            {
                engineLock->ReleaseMesh(meshId);
            }
        }
    }

    /// push the geometry, the platform reads it when it builds the mesh, throws when the platform can not create it
    void PushMeshData(Data &&data)
    {
        // a channel is empty or has one value per position
        const size_t count = data.mPositions.size();
        const auto checkChannel = [count](Channel channel, size_t size)
        {
            if ((size != 0) && (size != count))
            {
                throw std::runtime_error(std::format("mesh has {} {} values for {} positions", size, ChannelName(channel), count));
            }
        };
        checkChannel(Channel::Normal, data.mNormals.size());
        checkChannel(Channel::Tangent, data.mTangents.size());
        checkChannel(Channel::Color, data.mColors.size());
        checkChannel(Channel::UV0, data.mUV0.size());
        checkChannel(Channel::UV1, data.mUV1.size());

        // the parts follow each other, each a whole number of triangles inside the indices
        size_t next = 0;
        for (const SubMesh &subMesh : data.mSubMeshes)
        {
            if ((subMesh.mIndexStart < next) || ((subMesh.mIndexCount % 3) != 0) ||
                ((static_cast<size_t>(subMesh.mIndexStart) + subMesh.mIndexCount) > data.mIndices.size()))
            {
                throw std::runtime_error("mesh sub-mesh is outside the indices or out of order");
            }
            next = static_cast<size_t>(subMesh.mIndexStart) + subMesh.mIndexCount;
        }
        mData = std::move(data);

        // the box of the vertices, the editor picks a mesh with it before it tests its triangles
        mBounds = {};
        for (const Math::Vector3 &position : mData.mPositions)
        {
            mBounds.Add(position);
        }

        // the platform builds a new mesh from the new data, the renderer reads the id of the mesh every frame
        Release();
        if (auto engineLock = mEngine.lock())
        {
            mMeshId = engineLock->CreateMesh(mOwner.shared_from_this());
        }
        if (mMeshId == Id::Invalid)
        {
            throw std::runtime_error(std::format("Failed to create mesh, {} vertices", mData.VertexCount()));
        }
    }

    /// owner
    Mesh &mOwner;

    /// engine pointer
    EngineWeakPtr mEngine;

    /// geometry, kept for the platform to build the mesh again (after a lost device) and for the Library
    Data mData;

    /// box of the vertices, empty until the data is pushed
    Math::Bounds mBounds;

    /// engine mesh id
    Id::Type mMeshId;

    /// static map of asset names to paths
    static StringMap<std::string> mAssetPaths;
};

StringMap<std::string> Mesh::Impl::mAssetPaths;

//==============================================================================================================================================================================

/// constructs a mesh
Mesh::Mesh(const EngineWeakPtr &engine, const std::filesystem::path &path) : Asset(Type(), path), mImpl(Mesh::Impl::MakeUniquePtr(*this, engine)) {}

/// destroys mesh
Mesh::~Mesh()
{
    Release();
}

/// creates a smart pointer version of the mesh asset, it has no geometry until its data is pushed
AssetPtr Mesh::MakePtr(EngineWeakPtr &engine, const std::filesystem::path &path)
{
    return MeshPtr(new Mesh(engine, path));
}

/// register mesh name / path
void Mesh::Register(std::string_view name, std::string_view path)
{
    Mesh::Impl::Register(name, path);
}

/// find mesh path from name
Expected<std::string_view> Mesh::Find(std::string_view name)
{
    return Mesh::Impl::Find(name);
}

/// meshs are shared between all users of the same path
bool Mesh::Shareable() const
{
    return true;
}

/// meshs are cached in the Library
bool Mesh::SupportsLibrary() const
{
    return true;
}

#ifdef EDITOR
/// stamp an import of the mesh would have now, from the importer of its path and the meta of its asset info
Hash Mesh::ImportStamp() const
{
    return mImpl->ImportStamp();
}

/// list the size of the geometry for the editor, read only, a mesh has nothing to edit
void Mesh::GetEditorProperties(EditorProperties &properties) const
{
    const Data &data = GetMeshData();
    EditorProperty vertices("Vertices", EditorProperty::Type::Int, static_cast<int>(data.VertexCount()));
    vertices.mReadOnly = true;
    properties.push_back(vertices);

    // the channels the vertices have, by name
    std::string channelNames;
    for (size_t channel = 0; channel < ChannelCount; channel++)
    {
        if (data.Has(static_cast<Channel>(channel)))
        {
            channelNames += (channelNames.empty() ? "" : " ");
            channelNames += ChannelName(static_cast<Channel>(channel));
        }
    }
    EditorProperty channels("Channels", EditorProperty::Type::String, channelNames);
    channels.mReadOnly = true;
    properties.push_back(channels);
    EditorProperty triangles("Triangles", EditorProperty::Type::Int, static_cast<int>(data.mIndices.size() / 3));
    triangles.mReadOnly = true;
    properties.push_back(triangles);
    EditorProperty subMeshes("Sub-meshes", EditorProperty::Type::Int, static_cast<int>(SubMeshCount()));
    subMeshes.mReadOnly = true;
    properties.push_back(subMeshes);
}
#endif

/// serialize the geometry, throws when the mesh has none
void Mesh::Serialize(Serialized::Type &out, bool packed) const
{
    mImpl->Serialize(out, packed);
}

/// deserialize the geometry and push it, throws on bad data
void Mesh::Deserialize(const Serialized::Type &in, bool packed)
{
    mImpl->Deserialize(in, packed);
}

/// save a mesh, a mesh has no source to write
bool Mesh::Save() const
{
    return mImpl->Save();
}

/// load a mesh, it imports the source with the importer of its path and the meta of its asset info, a game build never imports
bool Mesh::Load()
{
    return mImpl->Load();
}

/// release a mesh
void Mesh::Release()
{
    mImpl->Release();
}

/// get mesh id, Id::Invalid until the data is pushed
Id::Type Mesh::GetMeshId()
{
    return mImpl->mMeshId;
}

/// push the geometry, the mesh keeps it and the platform reads it when it builds the mesh, throws when the platform can not create it
void Mesh::PushMeshData(Data &&data)
{
    mImpl->PushMeshData(std::move(data));
}

/// get the geometry, empty until it is pushed
const Mesh::Data &Mesh::GetMeshData() const
{
    return mImpl->mData;
}

/// get the box of the vertices
const Math::Bounds &Mesh::GetBounds() const
{
    return mImpl->mBounds;
}

/// number of parts, at least 1 once the geometry is pushed (a mesh without sub-meshes is one part)
size_t Mesh::SubMeshCount() const
{
    const Data &data = mImpl->mData;
    return !data.mSubMeshes.empty() ? data.mSubMeshes.size() : (data.mIndices.empty() ? 0 : 1);
}

/// part with an index, the whole mesh for part 0 of a mesh without sub-meshes, none past the last part
std::optional<Mesh::SubMesh> Mesh::GetSubMesh(size_t index) const
{
    const Data &data = mImpl->mData;
    if (!data.mSubMeshes.empty())
    {
        return (index < data.mSubMeshes.size()) ? std::optional<SubMesh>(data.mSubMeshes[index]) : std::nullopt;
    }
    if ((index == 0) && !data.mIndices.empty())
    {
        return SubMesh { 0, static_cast<uint32_t>(data.mIndices.size()), {} };
    }
    return std::nullopt;
}

/// whether the mesh has a channel, the position always once it has vertices
bool Mesh::Data::Has(Channel channel) const
{
    switch (channel)
    {
    case Channel::Position: return !mPositions.empty();
    case Channel::Normal: return !mNormals.empty();
    case Channel::Tangent: return !mTangents.empty();
    case Channel::Color: return !mColors.empty();
    case Channel::UV0: return !mUV0.empty();
    case Channel::UV1: return !mUV1.empty();
    }
    return false;
}

/// add a vertex with a position, a normal and its first texture coordinates, for a mesh that has those three channels only
void Mesh::Data::AddVertex(const Math::Vector3 &position, const Math::Vector3 &normal, const Math::Vector2 &uv)
{
    mPositions.push_back(position);
    mNormals.push_back(normal);
    mUV0.push_back(uv);
}

/// name of a channel, "Position", "Normal", "Tangent", "Color", "UV0" or "UV1"
const char *Mesh::ChannelName(Channel channel)
{
    switch (channel)
    {
    case Channel::Position: return "Position";
    case Channel::Normal: return "Normal";
    case Channel::Tangent: return "Tangent";
    case Channel::Color: return "Color";
    case Channel::UV0: return "UV0";
    case Channel::UV1: return "UV1";
    }
    return "Unknown";
}
