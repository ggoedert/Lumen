//==============================================================================================================================================================================
/// \file
/// \brief     Renderer
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================

#include "lRenderer.h"
#include "lAmbient.h"
#include "lMaterial.h"
#include "lGeometry.h"
#include "lShader.h"
#include "lTransform.h"
#include "lAssetManager.h"
#include "lSceneManager.h"
#include "lBuiltinResources.h"
#include "lDrawPrimitive.h"
#include "lMesh.h"
#include "lAssetPath.h"

/// \cond
#include <algorithm>
#include <charconv>
#include <optional>
/// \endcond

using namespace Lumen;

/// Lumen Hidden namespace
namespace Lumen::Hidden
{
    /// materials token, the materials of a renderer, one per sub-mesh of its mesh
    const std::string cMaterialsToken = std::string("Materials");

    /// materials token packed
    const Hash cMaterialsTokenPacked = Serialized::PackToken(cMaterialsToken);
}

/// Renderer::Impl class
class Renderer::Impl
{
    CLASS_NO_DEFAULT_CTOR(Impl);
    CLASS_NO_COPY_MOVE(Impl);
    CLASS_PTR_UNIQUEMAKER(Impl);
    friend class Renderer;

public:
    /// constructs a renderer
    explicit Impl(Renderer &owner, const EngineWeakPtr &engine) : mOwner(owner), mEngine(engine)
#ifdef EDITOR
        , mReload([this](const std::string &oldPath, const std::string &path) { Reload(oldPath, path); })
#endif
    {}

    /// serialize the materials, by their UUID, null for a sub-mesh without material, the empty ones at the end are dropped
    void Serialize(Serialized::Type &out, bool packed) const
    {
        out = packed ? Serialized::Type::array() : Serialized::Type::object();
        size_t count = mMaterials.size();
        while ((count > 0) && !mMaterials[count - 1])
        {
            count--;
        }
        if (count == 0)
        {
            return;
        }

        // a material without a UUID can not be referenced, it is saved as none
        Serialized::Type materials = Serialized::Type::array();
        for (size_t i = 0; i < count; i++)
        {
            Serialized::Type reference = nullptr;
            if (mMaterials[i] && !AssetManager::SerializeReference(reference, packed, *mMaterials[i]))
            {
                DebugLog::Warning("Material {} has no UUID and is not saved", mMaterials[i]->Path().generic_string());
                reference = nullptr;
            }
            materials.push_back(reference);
        }
        Serialized::SerializeValue(out, packed, Hidden::cMaterialsToken, Hidden::cMaterialsTokenPacked, materials);
    }

    /// deserialize the materials, a null entry is a sub-mesh without material, a renderer without "Materials" has none
    void Deserialize(const Serialized::Type &in, bool packed)
    {
        mMaterials.clear();

        Serialized::Type materials = {};
        if (Serialized::DeserializeValue(in, packed, Hidden::cMaterialsToken, Hidden::cMaterialsTokenPacked, materials))
        {
            if (!materials.is_array())
            {
                throw std::runtime_error("Unable to read the materials of the renderer");
            }
            for (const Serialized::Type &reference : materials)
            {
                mMaterials.push_back(reference.is_null() ? MaterialPtr() : LoadMaterial(reference, packed));
            }
        }
    }

    /// load the material of a reference, throws when it does not load
    static MaterialPtr LoadMaterial(const Serialized::Type &reference, bool packed)
    {
        Expected<AssetPtr> materialExp = AssetManager::LoadReference(Material::Type(), reference, packed);
        if (!materialExp.HasValue())
        {
            throw std::runtime_error(std::format("Unable to load material resource, {}", materialExp.Error()));
        }
        return static_pointer_cast<Material>(materialExp.Value());
    }

#ifdef EDITOR
    /// load the materials again when their source changed or moved, the one in use stays when the new one does not load
    void Reload(const std::string &oldPath, const std::string &path)
    {
        for (MaterialPtr &material : mMaterials)
        {
            if (material && AssetManager::SamePath(material->Path(), oldPath))
            {
                Expected<AssetPtr> materialExp = AssetManager::Load(Material::Type(), path);
                if (materialExp.HasValue())
                {
                    material = static_pointer_cast<Material>(materialExp.Value());
                }
                else
                {
                    DebugLog::Warning("Unable to reload material {}, {}", path, materialExp.Error());
                }
            }
        }
    }
#endif

    /// material that draws a sub-mesh: the one with its index, the last one for a sub-mesh past the end of the list, none for an empty entry
    [[nodiscard]] MaterialPtr MaterialOf(size_t subMesh) const
    {
        if (mMaterials.empty())
        {
            return nullptr;
        }
        return (subMesh < mMaterials.size()) ? mMaterials[subMesh] : mMaterials.back();
    }

    /// value of a property of a material, the one it sets or the default of its shader, the fallback when it has none of the type
    template <typename T>
    [[nodiscard]] static T MaterialValue(const Material &material, std::string_view name, const T &fallback)
    {
        auto value = material.GetValue(name);
        const T *typed = value.HasValue() ? std::get_if<T>(&value.Value()) : nullptr;
        return typed ? *typed : fallback;
    }

    /// render with a geometry, one draw per sub-mesh of its mesh with the material of the sub-mesh
    void Render()
    {
        // nothing is drawn until a material is set
        if (mMaterials.empty())
        {
            return;
        }
        auto engineLock = mEngine.lock();
        auto entity = mOwner.Entity().lock();
        auto geometry = entity ? std::static_pointer_cast<Geometry>(entity->Component(Geometry::Type()).lock()) : nullptr;
        MeshPtr mesh = geometry ? geometry->GetMesh() : nullptr;
        if (!engineLock || !mesh)
        {
            return;
        }

        Math::Matrix44 world;
        entity->Transform().lock()->GetWorldMatrix(world);

        // the ambient light of the object, the one at the center of the box of its mesh in the world, the same for all its sub-meshes
        const Math::Bounds &bounds = mesh->GetBounds();
        const Math::Vector3 localCenter = bounds.IsEmpty() ? Math::Vector3(0.f, 0.f, 0.f) : bounds.Center();
        const Math::Vector3 ambient = Ambient::Sample(world.Row3(3) + world.Row3(0) * localCenter.x + world.Row3(1) * localCenter.y + world.Row3(2) * localCenter.z);

        const size_t subMeshCount = mesh->SubMeshCount();
        for (size_t subMesh = 0; subMesh < subMeshCount; subMesh++)
        {
            MaterialPtr material = MaterialOf(subMesh);
            ShaderPtr shader = material ? material->GetShader() : nullptr;
            if (!shader)
            {
                continue;
            }

            // the base color texture is optional, the platform draws without one in white, a material of before the standard shader has its
            // texture as diffuseTex
            TexturePtr texture = MaterialValue<TexturePtr>(*material, "baseColorTex", TexturePtr());
            if (!texture)
            {
                texture = MaterialValue<TexturePtr>(*material, "diffuseTex", TexturePtr());
            }
            const Math::Vector4 color = MaterialValue<Math::Vector4>(*material, "baseColor", Math::Vector4(1.f, 1.f, 1.f, 1.f));
            const Math::Vector3 emissive = MaterialValue<Math::Vector3>(*material, "emissive", Math::Vector3(0.f, 0.f, 0.f));
            const float metallic = MaterialValue<float>(*material, "metallic", 0.f);
            const float roughness = MaterialValue<float>(*material, "roughness", 1.f);
            // how much a surface that is no metal reflects seen straight on, glTF's F0 from the index of refraction, colored and scaled by
            // KHR_materials_specular: ((ior - 1) / (ior + 1))^2 times the specular color, at most 1, times the specular factor
            const float ior = (std::max)(MaterialValue<float>(*material, "ior", 1.5f), 1.f);
            const float reflectance = ((ior - 1.f) / (ior + 1.f)) * ((ior - 1.f) / (ior + 1.f));
            const Math::Vector3 specularColor = MaterialValue<Math::Vector3>(*material, "specularColor", Math::Vector3(1.f, 1.f, 1.f));
            const float specularFactor = MaterialValue<float>(*material, "specular", 1.f);
            const Math::Vector3 specular((std::min)(reflectance * specularColor.x, 1.f) * specularFactor, (std::min)(reflectance * specularColor.y, 1.f) * specularFactor,
                (std::min)(reflectance * specularColor.z, 1.f) * specularFactor);
            engineLock->PostRenderCommand(DrawPrimitive::MakeUniquePtr(mesh->GetMeshId(), shader->GetShaderId(),
                texture ? texture->GetTextureId() : Id::Invalid, world, color, emissive, static_cast<uint32_t>(subMesh), metallic, roughness, ambient,
                specular));
        }
    }

#ifdef EDITOR
    /// mesh of the geometry of the entity, nullptr when it has none
    [[nodiscard]] MeshPtr EntityMesh() const
    {
        auto entity = mOwner.Entity().lock();
        auto geometry = entity ? std::static_pointer_cast<Geometry>(entity->Component(Geometry::Type()).lock()) : nullptr;
        return geometry ? geometry->GetMesh() : nullptr;
    }

    /// get the properties the editor shows, a material per sub-mesh of the mesh of the geometry (one at least), and the ones of the list past them, each named by its number
    /// and the name of its sub-mesh ("1 Yellow_Rubber"), or "(unused)" past the sub-meshes, a sub-mesh shows the material that draws it
    void GetEditorProperties(EditorProperties &properties) const
    {
        MeshPtr mesh = EntityMesh();
        const size_t subMeshCount = mesh ? mesh->SubMeshCount() : 0;
        const size_t slots = std::max<size_t>({ subMeshCount, mMaterials.size(), 1 });
        for (size_t slot = 0; slot < slots; slot++)
        {
            std::string name = std::to_string(slot + 1);
            if (slot < subMeshCount)
            {
                std::optional<Mesh::SubMesh> subMesh = mesh->GetSubMesh(slot);
                name += (subMesh && !subMesh->mName.empty()) ? (" " + subMesh->mName) : " Material";
            }
            else
            {
                name += (subMeshCount == 0) ? " Material" : " (unused)";
            }
            // a sub-mesh past the end of the list shows the last material, which draws it
            const MaterialPtr material = (slot < subMeshCount) ? MaterialOf(slot) : ((slot < mMaterials.size()) ? mMaterials[slot] : nullptr);
            properties.push_back(EditorProperty::MakeAsset(name, Material::Type(), material ? material->Path().generic_string() : std::string()));
        }
    }

    /// apply a property that was changed in the editor, the material of the slot its name starts with, the material at the path is loaded,
    /// the one in use stays when it does not load, an empty path leaves the slot without material, a slot past the end grows the list
    bool SetEditorProperty(const EditorProperty &property)
    {
        const std::string *path = std::get_if<std::string>(&property.mValue);
        size_t number = 0;
        const char *begin = property.mName.data();
        const char *end = begin + property.mName.size();
        if (!path || (std::from_chars(begin, end, number).ec != std::errc()) || (number == 0))
        {
            return false;
        }
        const size_t slot = number - 1;

        MaterialPtr material;
        if (!path->empty())
        {
            Expected<AssetPtr> materialExp = AssetManager::Load(Material::Type(), *path);
            if (!materialExp.HasValue())
            {
                DebugLog::Warning("Unable to load material {}, {}", *path, materialExp.Error());
                return false;
            }
            material = static_pointer_cast<Material>(materialExp.Value());
        }
        // the slots before it that the list did not reach keep the last material, which drew them
        if (slot >= mMaterials.size())
        {
            const MaterialPtr last = mMaterials.empty() ? nullptr : mMaterials.back();
            mMaterials.resize(slot + 1, last);
        }
        mMaterials[slot] = material;
        return true;
    }

    /// fit the list to a mesh of a number of sub-meshes, the materials past it are dropped and the missing ones are the last material, which
    /// drew them, an empty list or a mesh without sub-meshes leaves it as it is
    void FitMaterials(size_t subMeshCount)
    {
        if (mMaterials.empty() || (subMeshCount == 0))
        {
            return;
        }
        const MaterialPtr last = mMaterials.back();
        mMaterials.resize(subMeshCount, last);
    }

    /// load a material for the list, nullptr with a warning when it does not load
    [[nodiscard]] static MaterialPtr LoadMaterialPath(const std::filesystem::path &path)
    {
        Expected<AssetPtr> materialExp = AssetManager::Load(Material::Type(), path);
        if (!materialExp.HasValue())
        {
            DebugLog::Warning("Unable to load material {}, {}", path.generic_string(), materialExp.Error());
            return nullptr;
        }
        return static_pointer_cast<Material>(materialExp.Value());
    }

    /// take the materials of a mesh: a mesh that names the materials of its parts (a glTF mesh) gives one per sub-mesh, its sub-asset or the default material for a part
    /// without one or whose material does not load, a mesh that names none fits the list, or gives the default material to an empty one
    void UseMeshMaterials(const Mesh &mesh)
    {
        const size_t subMeshCount = mesh.SubMeshCount();
        bool namesMaterials = false;
        for (size_t subMesh = 0; subMesh < subMeshCount; subMesh++)
        {
            const std::optional<Mesh::SubMesh> part = mesh.GetSubMesh(subMesh);
            namesMaterials = namesMaterials || (part && !part->mMaterial.empty());
        }

        if (!namesMaterials)
        {
            if (mMaterials.empty())
            {
                mMaterials.push_back(LoadMaterialPath(BuiltinResources::sDefaultMaterialPath));
            }
            else
            {
                FitMaterials(subMeshCount);
            }
            return;
        }

        // the materials are sub-assets of the package of the mesh
        const std::filesystem::path package = AssetPath::SourcePath(mesh.Path());
        std::vector<MaterialPtr> materials;
        for (size_t subMesh = 0; subMesh < subMeshCount; subMesh++)
        {
            const std::optional<Mesh::SubMesh> part = mesh.GetSubMesh(subMesh);
            MaterialPtr material = (part && !part->mMaterial.empty()) ? LoadMaterialPath(AssetPath::SubAssetPath(package, part->mMaterial)) : nullptr;
            materials.push_back(material ? material : LoadMaterialPath(BuiltinResources::sDefaultMaterialPath));
        }
        mMaterials = std::move(materials);
    }
#endif

    /// owner
    Renderer &mOwner;

    /// engine pointer
    EngineWeakPtr mEngine;

    /// materials, the one with the index of a sub-mesh draws it, an empty entry draws nothing
    std::vector<MaterialPtr> mMaterials;

#ifdef EDITOR
    /// subscription to the reloads of assets
    ReloadSubscription mReload;
#endif
};

//==============================================================================================================================================================================

DEFINE_COMPONENT_TYPEINFO(Renderer);

/// constructs a renderer with an material
Renderer::Renderer(const EngineWeakPtr &engine, const EntityWeakPtr &entity) : Component(Type(), Name(), entity), mImpl(Renderer::Impl::MakeUniquePtr(*this, engine)) {}

/// creates a smart pointer version of the renderer component
ComponentPtr Renderer::MakePtr(const EngineWeakPtr &engine, const EntityWeakPtr &entity)
{
    return RendererPtr(new Renderer(engine, entity));
}

/// serialize
void Renderer::Serialize(Serialized::Type &out, bool packed) const
{
    mImpl->Serialize(out, packed);
}

/// deserialize
void Renderer::Deserialize(const Serialized::Type &in, bool packed)
{
    mImpl->Deserialize(in, packed);
}

/// render with a geometry
void Renderer::Render()
{
    mImpl->Render();
}

#ifdef EDITOR
/// get the properties the editor shows
void Renderer::GetEditorProperties(EditorProperties &properties) const
{
    mImpl->GetEditorProperties(properties);
}

/// apply a property that was changed in the editor
bool Renderer::SetEditorProperty(const EditorProperty &property)
{
    return mImpl->SetEditorProperty(property);
}

/// take the materials of a mesh
void Renderer::UseMeshMaterials(const MeshPtr &mesh)
{
    /// take the materials of a mesh, when the mesh of the geometry is set in the editor: the materials a glTF mesh names for its sub-meshes (the default material for a part
    /// without one), else the list fitted to its sub-meshes (the ones past them are dropped, the missing ones are the last material), the default material for an empty list
    if (mesh)
    {
        mImpl->UseMeshMaterials(*mesh);
    }
}
#endif
