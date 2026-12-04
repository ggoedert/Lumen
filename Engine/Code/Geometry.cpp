//==============================================================================================================================================================================
/// \file
/// \brief     Geometry
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================

#include "lGeometry.h"
#include "lRenderer.h"
#include "lEntity.h"
#include "lAssetManager.h"
#include "lSceneManager.h"

using namespace Lumen;

/// Lumen Hidden namespace
namespace Lumen::Hidden
{
    /// mesh type token
    const std::string cMeshTypeToken = std::string("Mesh");

    /// mesh type token packed
    const Hash cMeshTypeTokenPacked = Serialized::PackToken(cMeshTypeToken);
}

/// Geometry::Impl class
class Geometry::Impl
{
    CLASS_NO_COPY_MOVE(Impl);
    CLASS_PTR_UNIQUEMAKER(Impl);
    friend class Geometry;

public:
    /// constructs a geometry
    explicit Impl()
#ifdef EDITOR
        : mReload([this](const std::string &oldPath, const std::string &path) { Reload(oldPath, path); })
#endif
    {}

    /// serialize
    void Serialize(Serialized::Type &out, bool packed) const
    {
        // a geometry has no mesh until one is set, one without a UUID can not be referenced
        Serialized::Type reference;
        if (!mMesh || !AssetManager::SerializeReference(reference, packed, *mMesh))
        {
            out = Serialized::Type::object();
            return;
        }
        Serialized::SerializeValue(out, packed, Hidden::cMeshTypeToken, Hidden::cMeshTypeTokenPacked, reference);
    }

    /// deserialize
    void Deserialize(const Serialized::Type &in, bool packed)
    {
        mMesh.reset();

        // load mesh, a geometry serialized without a mesh has none
        Serialized::Type reference = {};
        if (!Serialized::DeserializeValue(in, packed, Hidden::cMeshTypeToken, Hidden::cMeshTypeTokenPacked, reference))
        {
            return;
        }
        Expected<AssetPtr> meshExp = AssetManager::LoadReference(Mesh::Type(), reference, packed);
        if (!meshExp.HasValue())
        {
            throw std::runtime_error(std::format("Unable to load mesh resource, {}", meshExp.Error()));
        }
        mMesh = static_pointer_cast<Mesh>(meshExp.Value());
    }

#ifdef EDITOR
    /// load the mesh again when its source changed or moved, the one in use stays when the new one does not load
    void Reload(const std::string &oldPath, const std::string &path)
    {
        if (mMesh && AssetManager::SamePath(mMesh->Path(), oldPath))
        {
            Expected<AssetPtr> meshExp = AssetManager::Load(Mesh::Type(), path);
            if (meshExp.HasValue())
            {
                mMesh = static_pointer_cast<Mesh>(meshExp.Value());
            }
            else
            {
                DebugLog::Warning("Unable to reload mesh {}, {}", path, meshExp.Error());
            }
        }
    }
#endif

    /// get mesh
    [[nodiscard]] const MeshPtr GetMesh() const { return mMesh;  }

    /// set mesh
    void SetMesh(const MeshPtr &mesh) { mMesh = mesh; }

#ifdef EDITOR
    /// name of the mesh property
    inline static const char *sMeshProperty = "Mesh";

    /// get the properties the editor shows, the mesh by its path
    void GetEditorProperties(EditorProperties &properties) const
    {
        properties.push_back(EditorProperty::MakeAsset(sMeshProperty, Mesh::Type(), mMesh ? mMesh->Path().generic_string() : std::string()));
    }

    /// apply a property that was changed in the editor, the mesh at the path is loaded, the one in use stays when it does not load, an empty path leaves no mesh
    bool SetEditorProperty(const EditorProperty &property)
    {
        const std::string *path = std::get_if<std::string>(&property.mValue);
        if ((property.mName != sMeshProperty) || !path)
        {
            return false;
        }
        if (path->empty())
        {
            mMesh.reset();
            return true;
        }
        Expected<AssetPtr> meshExp = AssetManager::Load(Mesh::Type(), *path);
        if (!meshExp.HasValue())
        {
            DebugLog::Warning("Unable to load mesh {}, {}", *path, meshExp.Error());
            return false;
        }
        mMesh = static_pointer_cast<Mesh>(meshExp.Value());
        return true;
    }
#endif

private:
    /// mesh
    MeshPtr mMesh;

#ifdef EDITOR
    /// subscription to the reloads of assets
    ReloadSubscription mReload;
#endif
};

//==============================================================================================================================================================================

DEFINE_COMPONENT_TYPEINFO(Geometry);

/// constructs a geometry with a mesh
Geometry::Geometry(const EntityWeakPtr &entity) : Component(Type(), Name(), entity), mImpl(Geometry::Impl::MakeUniquePtr()) {}

/// creates a smart pointer version of the geometry component
ComponentPtr Geometry::MakePtr(const EngineWeakPtr &engine, const EntityWeakPtr &entity)
{
    return ComponentPtr(new Geometry(entity));
}

/// serialize
void Geometry::Serialize(Serialized::Type &out, bool packed) const
{
    mImpl->Serialize(out, packed);
}

/// deserialize
void Geometry::Deserialize(const Serialized::Type &in, bool packed)
{
    mImpl->Deserialize(in, packed);
}

/// get mesh
const MeshPtr Geometry::GetMesh() const { return mImpl->GetMesh(); }

/// set mesh
void Geometry::SetMesh(const MeshPtr &mesh) { mImpl->SetMesh(mesh); }

#ifdef EDITOR
/// get the properties the editor shows
void Geometry::GetEditorProperties(EditorProperties &properties) const
{
    mImpl->GetEditorProperties(properties);
}

/// apply a property that was changed in the editor, the renderer of the entity takes the materials of a new mesh, an entity without one only gets the mesh
bool Geometry::SetEditorProperty(const EditorProperty &property)
{
    if (!mImpl->SetEditorProperty(property))
    {
        return false;
    }
    const MeshPtr mesh = mImpl->GetMesh();
    const EntityPtr entity = Entity().lock();
    const RendererPtr renderer = entity ? std::static_pointer_cast<Renderer>(entity->Component(Renderer::Type()).lock()) : nullptr;
    if (mesh && renderer)
    {
        renderer->UseMeshMaterials(mesh);
    }
    return true;
}
#endif
