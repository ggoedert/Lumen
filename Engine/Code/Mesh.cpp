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

    /// vertices token, the vertices of a mesh
    const std::string cVerticesToken = std::string("Vertices");

    /// vertices token packed
    const Hash cVerticesTokenPacked = Serialized::PackToken(cVerticesToken);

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
}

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
        Serialized::SerializeValue(out, packed, Hidden::cVerticesToken, Hidden::cVerticesTokenPacked,
            Serialized::Type::binary(std::vector<byte>(vertices, vertices + mData.mVertices.size() * sizeof(Vertex))));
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
        Serialized::Type vertices;
        Serialized::Type indices;
        if (!Serialized::DeserializeValue(in, packed, Hidden::cVerticesToken, Hidden::cVerticesTokenPacked, vertices) ||
            !Serialized::DeserializeValue(in, packed, Hidden::cIndicesToken, Hidden::cIndicesTokenPacked, indices))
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
        for (const Vertex &vertex : mData.mVertices)
        {
            mBounds.Add(vertex.mPosition);
        }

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
    EditorProperty vertices("Vertices", EditorProperty::Type::Int, static_cast<int>(data.mVertices.size()));
    vertices.mReadOnly = true;
    properties.push_back(vertices);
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
