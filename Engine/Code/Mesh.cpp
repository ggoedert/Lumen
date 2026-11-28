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

// the vertices are serialized as their bytes, eight floats each
static_assert(std::is_trivially_copyable_v<Mesh::Vertex> && (sizeof(Mesh::Vertex) == 8 * sizeof(float)), "Mesh::Vertex must be eight packed floats");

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
        if (mData.mVertices.empty())
        {
            throw std::runtime_error("mesh has no geometry");
        }
        const byte *vertices = reinterpret_cast<const byte *>(mData.mVertices.data());
        const byte *indices = reinterpret_cast<const byte *>(mData.mIndices.data());
        out = packed ? Serialized::Type::array() : Serialized::Type::object();
        Serialized::SerializeValue(out, packed, Serialized::cVerticesToken, Serialized::cVerticesTokenPacked,
            Serialized::Type::binary(std::vector<byte>(vertices, vertices + mData.mVertices.size() * sizeof(Vertex))));
        Serialized::SerializeValue(out, packed, Serialized::cIndicesToken, Serialized::cIndicesTokenPacked,
            Serialized::Type::binary(std::vector<byte>(indices, indices + mData.mIndices.size() * sizeof(uint32_t))));
        Serialized::SerializeValue(out, packed, Serialized::cImportStampToken, Serialized::cImportStampTokenPacked, mImportStamp);
    }

    /// deserialize the geometry and push it, throws on bad data, and in the editor when it was imported with other settings or another
    /// version of its importer than an import would use now
    void Deserialize(const Serialized::Type &in, bool packed)
    {
        Serialized::Type stamp;
        const Hash importStamp = (Serialized::DeserializeValue(in, packed, Serialized::cImportStampToken, Serialized::cImportStampTokenPacked, stamp) &&
            stamp.is_number_unsigned()) ? stamp.get<Hash>() : HASH_INVALID;
#ifdef EDITOR
        // the source file did not change but its .info or its importer may have, a game build never imports and keeps what it has
        if (importStamp != CurrentImportStamp())
        {
            throw OutOfDate("the import settings or the importer changed");
        }
#endif

        Serialized::Type vertices;
        Serialized::Type indices;
        if (!Serialized::DeserializeValue(in, packed, Serialized::cVerticesToken, Serialized::cVerticesTokenPacked, vertices) ||
            !Serialized::DeserializeValue(in, packed, Serialized::cIndicesToken, Serialized::cIndicesTokenPacked, indices))
        {
            throw std::runtime_error("mesh data is incomplete");
        }
        if (!vertices.is_binary() || !indices.is_binary())
        {
            throw std::runtime_error("mesh data is invalid");
        }

        const std::vector<byte> &vertexBytes = vertices.get_binary();
        const std::vector<byte> &indexBytes = indices.get_binary();
        if (vertexBytes.empty() || ((vertexBytes.size() % sizeof(Vertex)) != 0) || ((indexBytes.size() % (3 * sizeof(uint32_t))) != 0))
        {
            throw std::runtime_error("mesh data has the wrong size");
        }

        Data data;
        data.mVertices.resize(vertexBytes.size() / sizeof(Vertex));
        data.mIndices.resize(indexBytes.size() / sizeof(uint32_t));
        std::memcpy(data.mVertices.data(), vertexBytes.data(), vertexBytes.size());
        std::memcpy(data.mIndices.data(), indexBytes.data(), indexBytes.size());
        for (uint32_t index : data.mIndices)
        {
            if (index >= data.mVertices.size())
            {
                throw std::runtime_error("mesh index is past the last vertex");
            }
        }

        PushMeshData(std::move(data));
        mImportStamp = importStamp;
    }

#ifdef EDITOR
    /// stamp an import of the mesh would have now, from its importer and the meta of its asset info
    Hash CurrentImportStamp() const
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
            mImportStamp = MeshImporter::Stamp(path, meta);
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
        mData = std::move(data);

        // the platform builds a new mesh from the new data, the renderer reads the id of the mesh every frame
        Release();
        if (auto engineLock = mEngine.lock())
        {
            mMeshId = engineLock->CreateMesh(mOwner.shared_from_this());
        }
        if (mMeshId == Id::Invalid)
        {
            throw std::runtime_error(std::format("Failed to create mesh, {} vertices", mData.mVertices.size()));
        }
    }

    /// owner
    Mesh &mOwner;

    /// engine pointer
    EngineWeakPtr mEngine;

    /// geometry, kept for the platform to build the mesh again (after a lost device) and for the Library
    Data mData;

    /// stamp of the import that made the geometry, stored in the Library entry, HASH_INVALID when unknown
    Hash mImportStamp = HASH_INVALID;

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
