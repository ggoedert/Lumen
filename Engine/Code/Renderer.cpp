//==============================================================================================================================================================================
/// \file
/// \brief     Renderer
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================

#include "lRenderer.h"
#include "lMaterial.h"
#include "lGeometry.h"
#include "lShader.h"
#include "lTransform.h"
#include "lAssetManager.h"
#include "lSceneManager.h"
#include "lDrawPrimitive.h"

using namespace Lumen;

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

    /// serialize
    void Serialize(Serialized::Type &out, bool packed) const
    {
        // a renderer has no material until one is set, one without a UUID can not be referenced
        Serialized::Type reference;
        if (!mMaterial || !AssetManager::SerializeReference(reference, packed, *mMaterial))
        {
            out = Serialized::Type::object();
            return;
        }
        Serialized::SerializeValue(out, packed, Serialized::cMaterialTypeToken, Serialized::cMaterialTypeTokenPacked, reference);
    }

    /// deserialize
    void Deserialize(const Serialized::Type &in, bool packed)
    {
        mMaterial.reset();

        // load material, a renderer serialized without a material has none
        Serialized::Type reference = {};
        if (!Serialized::DeserializeValue(in, packed, Serialized::cMaterialTypeToken, Serialized::cMaterialTypeTokenPacked, reference))
        {
            return;
        }
        Expected<AssetPtr> materialExp = AssetManager::LoadReference(Material::Type(), reference, packed);
        if (!materialExp.HasValue())
        {
            throw std::runtime_error(std::format("Unable to load material resource, {}", materialExp.Error()));
        }
        mMaterial = static_pointer_cast<Material>(materialExp.Value());
    }

#ifdef EDITOR
    /// load the material again when its source changed or moved, the one in use stays when the new one does not load
    void Reload(const std::string &oldPath, const std::string &path)
    {
        if (mMaterial && AssetManager::SamePath(mMaterial->Path(), oldPath))
        {
            Expected<AssetPtr> materialExp = AssetManager::Load(Material::Type(), path);
            if (materialExp.HasValue())
            {
                mMaterial = static_pointer_cast<Material>(materialExp.Value());
            }
            else
            {
                DebugLog::Warning("Unable to reload material {}, {}", path, materialExp.Error());
            }
        }
    }
#endif

    /// get material
    [[nodiscard]] MaterialPtr GetMaterial() const { return mMaterial; }

    /// set material
    void SetMaterial(const MaterialPtr &material) { mMaterial = material; }

    /// value of a property of the material, the one it sets or the default of its shader, the fallback when it has none of the type
    template <typename T>
    [[nodiscard]] T MaterialValue(std::string_view name, const T &fallback) const
    {
        auto value = mMaterial->GetValue(name);
        const T *typed = value.HasValue() ? std::get_if<T>(&value.Value()) : nullptr;
        return typed ? *typed : fallback;
    }

    /// render with a geometry
    void Render()
    {
        // nothing is drawn until a material is set
        if (!mMaterial)
        {
            return;
        }
        if (auto engineLock = mEngine.lock())
        {
            if (auto entity = mOwner.Entity().lock())
            {
                if (auto geometry = std::static_pointer_cast<Geometry>(entity->Component(Geometry::Type()).lock()))
                {
                    MeshPtr mesh = geometry->GetMesh();
                    ShaderPtr shader = mMaterial->GetShader();
                    // the base color texture is optional, the platform draws without one in white, a material of before the standard
                    // shader has its texture as diffuseTex
                    TexturePtr texture = MaterialValue<TexturePtr>("baseColorTex", TexturePtr());
                    if (!texture)
                    {
                        texture = MaterialValue<TexturePtr>("diffuseTex", TexturePtr());
                    }
                    const Math::Vector4 color = MaterialValue<Math::Vector4>("baseColor", Math::Vector4(1.f, 1.f, 1.f, 1.f));
                    const Math::Vector3 emissive = MaterialValue<Math::Vector3>("emissive", Math::Vector3(0.f, 0.f, 0.f));
                    if (mesh && shader)
                    {
                        Math::Matrix44 world;
                        entity->Transform().lock()->GetWorldMatrix(world);
                        engineLock->PostRenderCommand(DrawPrimitive::MakeUniquePtr(mesh->GetMeshId(), shader->GetShaderId(),
                            texture ? texture->GetTextureId() : Id::Invalid, world, color, emissive));
                    }
                }
            }
        }
    }

#ifdef EDITOR
    /// name of the material property
    inline static const char *sMaterialProperty = "Material";

    /// get the properties the editor shows, the material by its path
    void GetEditorProperties(EditorProperties &properties) const
    {
        properties.push_back(EditorProperty::MakeAsset(sMaterialProperty, Material::Type(), mMaterial ? mMaterial->Path().generic_string() : std::string()));
    }

    /// apply a property that was changed in the editor, the material at the path is loaded, the one in use stays when it does not load,
    /// an empty path leaves no material
    bool SetEditorProperty(const EditorProperty &property)
    {
        const std::string *path = std::get_if<std::string>(&property.mValue);
        if ((property.mName != sMaterialProperty) || !path)
        {
            return false;
        }
        if (path->empty())
        {
            mMaterial.reset();
            return true;
        }
        Expected<AssetPtr> materialExp = AssetManager::Load(Material::Type(), *path);
        if (!materialExp.HasValue())
        {
            DebugLog::Warning("Unable to load material {}, {}", *path, materialExp.Error());
            return false;
        }
        mMaterial = static_pointer_cast<Material>(materialExp.Value());
        return true;
    }
#endif

    /// owner
    Renderer &mOwner;

    /// engine pointer
    EngineWeakPtr mEngine;

    /// material
    MaterialPtr mMaterial;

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
#endif
