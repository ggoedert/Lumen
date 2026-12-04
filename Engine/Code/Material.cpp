//==============================================================================================================================================================================
/// \file
/// \brief     Material
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================

#include "lDefs.h"
#include "lStringMap.h"
#include "lMaterial.h"
#include "lTexture.h"
#include "lRenderer.h"
#include "lShader.h"
#include "lAssetManager.h"
#include "lAssetPath.h"
#include "lMaterialImporter.h"

/// \cond
#include <algorithm>
/// \endcond

using namespace Lumen;

/// Material::Impl class
class Material::Impl
{
    CLASS_NO_DEFAULT_CTOR(Impl);
    CLASS_NO_COPY_MOVE(Impl);
    CLASS_PTR_UNIQUEMAKER(Impl);
    friend class Material;

public:
    /// constructs a material
    explicit Impl(Material &owner) : mOwner(owner)
#ifdef EDITOR
        , mReload([this](const std::string &oldPath, const std::string &path) { Reload(oldPath, path); })
#endif
    {}

    /// destructor
    ~Impl() { Release(); }

    /// register material name / path
    static void Register(std::string_view name, std::string_view path)
    {
        // register asset
        mAssetPaths.insert_or_assign(std::string(name), path);
    }

    /// find material path from name
    static Expected<std::string_view> Find(std::string_view name)
    {
        // find asset
        auto it = mAssetPaths.find(name);
        if (it != mAssetPaths.end())
        {
            return it->second;
        }

        // none found
        return Expected<std::string_view>::Unexpected(std::format("Material path for '{}' not found", name));
    }

    /// serialize
    void Serialize(Serialized::Type &out, bool packed) const
    {
        // the shader is referenced like a texture, by its UUID
        Serialized::Type shaderReference;
        if (AssetManager::SerializeReference(shaderReference, packed, *mShader))
        {
            Serialized::SerializeValue(out, packed, Material::cShaderTypeToken, Material::cShaderTypeTokenPacked, shaderReference);
        }

        Serialized::Type propertiesObj = Serialized::Type::object();
        for (const auto &[key, value] : mProperties)
        {
            if (std::holds_alternative<int>(value))
            {
                propertiesObj[key] = std::get<int>(value);
            }
            else if (std::holds_alternative<float>(value))
            {
                propertiesObj[key] = std::get<float>(value);
            }
            else if (const bool *boolValue = std::get_if<bool>(&value))
            {
                propertiesObj[key] = *boolValue;
            }
            else if (const Math::Vector3 *color3 = std::get_if<Math::Vector3>(&value))
            {
                propertiesObj[key] = Serialized::Type::array({ color3->x, color3->y, color3->z });
            }
            else if (const Math::Vector4 *color = std::get_if<Math::Vector4>(&value))
            {
                propertiesObj[key] = Serialized::Type::array({ color->x, color->y, color->z, color->w });
            }
            else if (std::holds_alternative<Lumen::TexturePtr>(value))
            {
                Serialized::Type textureValue = {};
                auto tex = std::get<Lumen::TexturePtr>(value);
                if (tex)
                {
                    Serialized::Type reference;
                    if (AssetManager::SerializeReference(reference, packed, *tex))
                    {
                        Serialized::SerializeValue(textureValue, packed, Material::cTextureTypeToken, Material::cTextureTypeTokenPacked, reference);
                    }
                }
                propertiesObj[key] = textureValue;
            }
        }
        Serialized::SerializeValue(out, packed, Material::cPropertiesToken, Material::cPropertiesTokenPacked, propertiesObj);
    }

    /// deserialize
    void Deserialize(const Serialized::Type &in, bool packed)
    {
        mShader.reset();
        mProperties.clear();

        // load shader
        Serialized::Type shaderRef = {};
        Serialized::DeserializeValue(in, packed, Material::cShaderTypeToken, Material::cShaderTypeTokenPacked, shaderRef);
        if (shaderRef.empty())
        {
            throw std::runtime_error(std::format("Unable to load material resource, no shader in material asset"));
        }
        Expected<AssetPtr> shaderExp = AssetManager::LoadReference(Shader::Type(), shaderRef, packed);
        if (!shaderExp.HasValue())
        {
            throw std::runtime_error(std::format("Unable to load shader resource, {}", shaderExp.Error()));
        }
        mShader = static_pointer_cast<Shader>(shaderExp.Value());

        // load properties
        Serialized::Type propertiesObj = Serialized::Type::object();
        if (Serialized::DeserializeValue(in, packed, Material::cPropertiesToken, Material::cPropertiesTokenPacked, propertiesObj))
        {
            // the type of a property is the type of its value, the same way Serialize wrote it
            for (auto &inProperty : propertiesObj.items())
            {
                const Serialized::Type &value = inProperty.value();
                const Shader::Slot *slot = mShader->FindSlot(inProperty.key());
                if (value.is_number() && slot && (slot->mKind == Shader::Slot::Kind::Float))
                {
                    // a float slot written as a whole number (1 rather than 1.0) is still a float
                    SetProperty(inProperty.key(), value.get<float>());
                }
                else if (value.is_number_integer())
                {
                    SetProperty(inProperty.key(), value.get<int>());
                }
                else if (value.is_number_float())
                {
                    SetProperty(inProperty.key(), value.get<float>());
                }
                else if (value.is_boolean())
                {
                    SetProperty(inProperty.key(), value.get<bool>());
                }
                else if (IsColor(value))
                {
                    // a color, an array of 3 or 4 numbers (a packed texture reference is an array too, of a key and binary bytes)
                    if (value.size() == 3)
                    {
                        SetProperty(inProperty.key(), Math::Vector3(value[0].get<float>(), value[1].get<float>(), value[2].get<float>()));
                    }
                    else
                    {
                        SetProperty(inProperty.key(), Math::Vector4(value[0].get<float>(), value[1].get<float>(), value[2].get<float>(), value[3].get<float>()));
                    }
                }
                else if (value.is_null() || value.is_structured())
                {
                    // a texture, referenced by its UUID, a texture property that was not set has no reference
                    Serialized::Type reference = {};
                    if (!Serialized::DeserializeValue(value, packed, Material::cTextureTypeToken, Material::cTextureTypeTokenPacked, reference))
                    {
                        SetProperty(inProperty.key(), TexturePtr());
                        continue;
                    }

                    // load texture
                    Expected<AssetPtr> textureExp = AssetManager::LoadReference(Texture::Type(), reference, packed);
                    if (!textureExp.HasValue())
                    {
                        throw std::runtime_error(std::format("Unable to load the texture of material property {}, {}", inProperty.key(), textureExp.Error()));
                    }
                    SetProperty(inProperty.key(), static_pointer_cast<Texture>(textureExp.Value()));
                }
                else
                {
                    throw std::runtime_error(std::format("Unable to read material property {}, unknown value type", inProperty.key()));
                }
            }
        }
    }

#ifdef EDITOR
    /// load the shader and the textures again when their source changed or moved, what is in use stays when the new one does not load
    void Reload(const std::string &oldPath, const std::string &path)
    {
        if (mShader && AssetManager::SamePath(mShader->Path(), oldPath))
        {
            Expected<AssetPtr> shaderExp = AssetManager::Load(Shader::Type(), path);
            if (shaderExp.HasValue())
            {
                mShader = static_pointer_cast<Shader>(shaderExp.Value());
            }
            else
            {
                DebugLog::Warning("Unable to reload shader {}, {}", path, shaderExp.Error());
            }
        }
        for (auto &[name, value] : mProperties)
        {
            TexturePtr *texture = std::get_if<TexturePtr>(&value);
            if (texture && *texture && AssetManager::SamePath((*texture)->Path(), oldPath))
            {
                Expected<AssetPtr> textureExp = AssetManager::Load(Texture::Type(), path);
                if (textureExp.HasValue())
                {
                    *texture = static_pointer_cast<Texture>(textureExp.Value());
                }
                else
                {
                    DebugLog::Warning("Unable to reload texture {}, {}", path, textureExp.Error());
                }
            }
        }
    }
#endif

    /// set property
    void SetProperty(std::string_view name, const PropertyValue &property)
    {
        //DebugLog::Info("Renderer::SetProperty {} to {}", name, property);
        mProperties.insert_or_assign(std::string(name), property);
    }

    /// get property
    [[nodiscard]] Expected<PropertyValue> GetProperty(std::string_view name) const
    {
        auto it = mProperties.find(name);
        if (it != mProperties.end())
        {
            return it->second;
        }
        return Expected<PropertyValue>::Unexpected(std::format("Property '{}' not found", name));
    }

    /// get the value of a property, the one the material sets, else the default of the slot of its shader
    [[nodiscard]] Expected<PropertyValue> GetValue(std::string_view name) const
    {
        auto it = mProperties.find(name);
        if (it != mProperties.end())
        {
            return it->second;
        }
        if (const Shader::Slot *slot = mShader ? mShader->FindSlot(name) : nullptr)
        {
            return SlotDefault(*slot);
        }
        return Expected<PropertyValue>::Unexpected(std::format("Property '{}' not found", name));
    }

    /// default value of a slot, as the type a material keeps it as
    static PropertyValue SlotDefault(const Shader::Slot &slot)
    {
        switch (slot.mKind)
        {
        case Shader::Slot::Kind::Float:
            return slot.mDefault.x;
        case Shader::Slot::Kind::Int:
        case Shader::Slot::Kind::Choice:
            return static_cast<int>(slot.mDefault.x);
        case Shader::Slot::Kind::Bool:
            return slot.mDefault.x != 0.f;
        case Shader::Slot::Kind::Color:
            return PropertyValue(std::in_place_type<Math::Vector4>, slot.mDefault);
        case Shader::Slot::Kind::Color3:
            return PropertyValue(std::in_place_type<Math::Vector3>, slot.mDefault.x, slot.mDefault.y, slot.mDefault.z);
        case Shader::Slot::Kind::Texture:
            break;
        }
        return TexturePtr();
    }

    /// whether a serialized value is a color, an array of 3 or 4 numbers
    static bool IsColor(const Serialized::Type &value)
    {
        if (!value.is_array() || ((value.size() != 3) && (value.size() != 4)))
        {
            return false;
        }
        return std::all_of(value.begin(), value.end(), [](const Serialized::Type &item) { return item.is_number(); });
    }

    /// save material
    bool Save() const
    {
        const std::filesystem::path &path = mOwner.Path();
        Lumen::DebugLog::Info("Material::Impl::Save {}", path.generic_string());
        if (AssetPath::IsSubAsset(path))
        {
            Lumen::DebugLog::Error("Unable to save material {}, it is part of its package, which is its source", path.generic_string());
            return false;
        }
        if (!mShader)
        {
            Lumen::DebugLog::Error("Unable to save material {}, it has no shader", path.generic_string());
            return false;
        }

        // write the source, then refresh the Library (best effort)
        Serialized::Type data;
        Serialize(data, FileSystem::IsPacked(path));
        if (!FileSystem::WriteSerializedData(path, data))
        {
            return false;
        }
        if (!AssetManager::UpdateLibrary(mOwner))
        {
            Lumen::DebugLog::Warning("Unable to update the Library entry of {}", path.generic_string());
        }
        return true;
    }

    /// load material from its source, a material file in our own format, or a material inside a package (a glTF file) that its importer makes as the data of a material file
    bool Load()
    {
        const std::filesystem::path &path = mOwner.Path();
        Lumen::DebugLog::Info("Material::Impl::Load {}", path.generic_string());
        if (!AssetPath::IsSubAsset(path))
        {
            return AssetManager::DeserializeSource(mOwner);
        }
#ifdef EDITOR
        auto assetInfoExpected = AssetManager::GetAssetInfo(path);
        if (!assetInfoExpected)
        {
            Lumen::DebugLog::Error("Unable to import material {}, {}", path.generic_string(), assetInfoExpected.Error());
            return false;
        }
        auto dataExpected = MaterialImporter::Import(path, assetInfoExpected.Value()->Meta());
        if (!dataExpected)
        {
            Lumen::DebugLog::Error("Unable to import material {}, {}", path.generic_string(), dataExpected.Error());
            return false;
        }
        try
        {
            Deserialize(dataExpected.Value(), false);
        }
        catch (const std::exception &e)
        {
            Lumen::DebugLog::Error("Unable to import material {}, {}", path.generic_string(), e.what());
            return false;
        }
        return true;
#else
        // a game build never imports, a material inside a package comes from its Library entry
        return false;
#endif
    }

#ifdef EDITOR
    /// stamp an import of the material would have now, for a material inside a package, HASH_INVALID for a material file, which is not imported
    Hash ImportStamp() const
    {
        if (!AssetPath::IsSubAsset(mOwner.Path()))
        {
            return HASH_INVALID;
        }
        auto assetInfoExpected = AssetManager::GetAssetInfo(mOwner.Path());
        return assetInfoExpected ? MaterialImporter::Stamp(mOwner.Path(), assetInfoExpected.Value()->Meta()) : HASH_INVALID;
    }
#endif

    /// release material
    void Release() {}

    /// get shader
    [[nodiscard]] ShaderPtr GetShader() const { return mShader; }

    /// set shader
    void SetShader(const ShaderPtr &shader) { mShader = shader; }

#ifdef EDITOR
    /// list the properties the editor shows: the shader, the slots of the shader in its order, each with the value the material sets or the
    /// default of the slot, then the properties the shader has no slot for, sorted by name, a shader and a texture are the path of their asset
    void GetEditorProperties(EditorProperties &properties) const
    {
        properties.push_back(EditorProperty::MakeAsset(sShaderProperty, Shader::Type(), mShader ? mShader->Path().generic_string() : std::string()));

        // the slots of the shader, a slot the material does not set shows its default
        std::span<const Shader::Slot> slots = mShader ? mShader->Slots() : std::span<const Shader::Slot>();
        for (const Shader::Slot &slot : slots)
        {
            auto it = mProperties.find(slot.mName);
            const PropertyValue value = (it != mProperties.end()) ? it->second : SlotDefault(slot);
            if (slot.mKind == Shader::Slot::Kind::Choice)
            {
                const int *index = std::get_if<int>(&value);
                properties.push_back(EditorProperty::MakeChoice(slot.mName, index ? *index : 0, std::vector<std::string>(slot.mChoices.begin(), slot.mChoices.end())));
                continue;
            }
            AddEditorProperty(properties, slot.mName, value, slot.mMin, slot.mMax);
        }

        // the map has no order, the names are sorted so the list is the same on every frame
        std::vector<std::string_view> names;
        names.reserve(mProperties.size());
        for (const auto &[name, value] : mProperties)
        {
            if (!mShader || !mShader->FindSlot(name))
            {
                names.push_back(name);
            }
        }
        std::sort(names.begin(), names.end());
        for (std::string_view name : names)
        {
            AddEditorProperty(properties, name, mProperties.find(name)->second, 0.f, 0.f);
        }
    }

    /// add the editor property of a value, shown as the type it holds
    static void AddEditorProperty(EditorProperties &properties, std::string_view name, const PropertyValue &value, float min, float max)
    {
        if (const int *intValue = std::get_if<int>(&value))
        {
            properties.push_back({ name, EditorProperty::Type::Int, *intValue });
        }
        else if (const float *floatValue = std::get_if<float>(&value))
        {
            properties.push_back({ name, EditorProperty::Type::Float, *floatValue, min, max });
        }
        else if (const bool *boolValue = std::get_if<bool>(&value))
        {
            properties.push_back({ name, EditorProperty::Type::Bool, *boolValue });
        }
        else if (const Math::Vector3 *color3 = std::get_if<Math::Vector3>(&value))
        {
            properties.push_back({ name, EditorProperty::Type::Color3, *color3 });
        }
        else if (const Math::Vector4 *color = std::get_if<Math::Vector4>(&value))
        {
            properties.push_back({ name, EditorProperty::Type::Color, *color });
        }
        else if (const TexturePtr *texture = std::get_if<TexturePtr>(&value))
        {
            properties.push_back(EditorProperty::MakeAsset(name, Texture::Type(), *texture ? (*texture)->Path().generic_string() : std::string()));
        }
    }

    /// apply a property that was changed in the editor, a property keeps the type it has, a slot of the shader the material does not set yet takes the type of the slot,
    /// the asset of a path is loaded and the one in use stays when it does not load, an empty path leaves a texture property without texture, a material always has a shader
    bool SetEditorProperty(const EditorProperty &property)
    {
        const std::string *path = std::get_if<std::string>(&property.mValue);
        if (property.mName == sShaderProperty)
        {
            if (!path)
            {
                return false;
            }
            if (path->empty())
            {
                DebugLog::Warning("A material can not be left without a shader");
                return false;
            }
            Expected<AssetPtr> shaderExp = AssetManager::Load(Shader::Type(), *path);
            if (!shaderExp.HasValue())
            {
                DebugLog::Warning("Unable to load shader {}, {}", *path, shaderExp.Error());
                return false;
            }
            mShader = static_pointer_cast<Shader>(shaderExp.Value());
            return true;
        }

        // the type the value is kept as: the one it has, else the one of the slot
        PropertyValue current;
        auto propertyIt = mProperties.find(property.mName);
        if (propertyIt != mProperties.end())
        {
            current = propertyIt->second;
        }
        else if (const Shader::Slot *slot = mShader ? mShader->FindSlot(property.mName) : nullptr)
        {
            current = SlotDefault(*slot);
        }
        else
        {
            return false;
        }

        if (std::holds_alternative<TexturePtr>(current))
        {
            if (!path)
            {
                return false;
            }
            if (path->empty())
            {
                mProperties.insert_or_assign(property.mName, TexturePtr());
                return true;
            }
            Expected<AssetPtr> textureExp = AssetManager::Load(Texture::Type(), *path);
            if (!textureExp.HasValue())
            {
                DebugLog::Warning("Unable to load texture {}, {}", *path, textureExp.Error());
                return false;
            }
            mProperties.insert_or_assign(property.mName, static_pointer_cast<Texture>(textureExp.Value()));
            return true;
        }

        // the editor sends the value as the type it showed, which is the type the material keeps
        PropertyValue value;
        if (const int *intValue = std::get_if<int>(&property.mValue); intValue && std::holds_alternative<int>(current))
        {
            value = *intValue;
        }
        else if (const float *floatValue = std::get_if<float>(&property.mValue); floatValue && std::holds_alternative<float>(current))
        {
            value = *floatValue;
        }
        else if (const bool *boolValue = std::get_if<bool>(&property.mValue); boolValue && std::holds_alternative<bool>(current))
        {
            value = *boolValue;
        }
        else if (const Math::Vector3 *color3 = std::get_if<Math::Vector3>(&property.mValue); color3 && std::holds_alternative<Math::Vector3>(current))
        {
            value = *color3;
        }
        else if (const Math::Vector4 *color = std::get_if<Math::Vector4>(&property.mValue); color && std::holds_alternative<Math::Vector4>(current))
        {
            value = *color;
        }
        else
        {
            return false;
        }
        mProperties.insert_or_assign(property.mName, value);
        return true;
    }

    /// name of the shader property
    inline static const char *sShaderProperty = "Shader";
#endif

private:
    /// owner
    Material &mOwner;

    /// shader
    ShaderPtr mShader;

    /// map of properties
    StringMap<PropertyValue> mProperties;

#ifdef EDITOR
    /// subscription to the reloads of assets
    ReloadSubscription mReload;
#endif

    /// static map of asset names to paths
    static StringMap<std::string> mAssetPaths;
};

StringMap<std::string> Material::Impl::mAssetPaths;

//==============================================================================================================================================================================

/// properties token
const std::string Material::cPropertiesToken = std::string("Properties");

/// properties token packed
const Hash Material::cPropertiesTokenPacked = Serialized::PackToken(Material::cPropertiesToken);

/// texture type token
const std::string Material::cTextureTypeToken = std::string("Texture");

/// texture type token packed
const Hash Material::cTextureTypeTokenPacked = Serialized::PackToken(Material::cTextureTypeToken);

/// shader type token
const std::string Material::cShaderTypeToken = std::string("Shader");

/// shader type token packed
const Hash Material::cShaderTypeTokenPacked = Serialized::PackToken(Material::cShaderTypeToken);

/// constructs a material
Material::Material(const std::filesystem::path &path) : Asset(Type(), path), mImpl(Material::Impl::MakeUniquePtr(*this)) {}

/// custom smart pointer maker
Expected<AssetPtr> Material::MakePtr(const std::filesystem::path &path)
{
    return MaterialPtr(new Material(path));
}

/// register material name / path
void Material::Register(std::string_view name, std::string_view path)
{
    Material::Impl::Register(name, path);
}

/// find material path from name
Expected<std::string_view> Material::Find(std::string_view name)
{
    return Material::Impl::Find(name);
}

/// materials are cached in the Library
bool Material::SupportsLibrary() const
{
    return true;
}

#ifdef EDITOR
/// stamp an import of the material would have now, HASH_INVALID for a material file
Hash Material::ImportStamp() const
{
    return mImpl->ImportStamp();
}
#endif

/// serialize
void Material::Serialize(Serialized::Type &out, bool packed) const
{
    mImpl->Serialize(out, packed);
}

/// deserialize
void Material::Deserialize(const Serialized::Type &in, bool packed)
{
    mImpl->Deserialize(in, packed);
}

/// save material
bool Material::Save() const
{
    return mImpl->Save();
}

/// load material
bool Material::Load()
{
    return mImpl->Load();
}

/// release material
void Material::Release()
{
    mImpl->Release();
}

/// set property
void Material::SetProperty(std::string_view name, const PropertyValue &property) { mImpl->SetProperty(name, property); }

/// get property
[[nodiscard]] Expected<Material::PropertyValue> Material::GetProperty(std::string_view name) const { return mImpl->GetProperty(name); }

/// get the value of a property, the one the material sets, else the default of the slot of its shader
[[nodiscard]] Expected<Material::PropertyValue> Material::GetValue(std::string_view name) const { return mImpl->GetValue(name); }

/// get shader
ShaderPtr Material::GetShader() const
{
    return mImpl->GetShader();
}

/// set shader
void Material::SetShader(const ShaderPtr &shader)
{
    mImpl->SetShader(shader);
}

#ifdef EDITOR
/// get the properties the editor shows
void Material::GetEditorProperties(EditorProperties &properties) const
{
    mImpl->GetEditorProperties(properties);
}

/// apply a property that was changed in the editor
bool Material::SetEditorProperty(const EditorProperty &property)
{
    return mImpl->SetEditorProperty(property);
}
#endif
