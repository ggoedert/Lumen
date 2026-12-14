//==============================================================================================================================================================================
/// \file
/// \brief     Shader
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================

#include "lShader.h"
#include "lStringMap.h"

using namespace Lumen;

namespace Lumen::Hidden
{
    /// name token
    const std::string cNameToken = std::string("Name");

    /// name token packed
    const Hash cNameTokenPacked = Serialized::PackToken(cNameToken);

    /// names of the alpha modes of the standard shader, those of glTF
    static constexpr const char *cAlphaModes[] = { "Opaque", "Mask", "Blend" };

    /// slots of the standard shader, the core material by its names, every texture is optional, metallic is 0 by default so a new material is not a metal, imported one sets it;
    /// ior, specular and specularColor are those of KHR_materials_ior and KHR_materials_specular, how much a surface that is no metal reflects (4% by default)
    static const Shader::Slot cStandardSlots[] =
    {
        { "baseColor",            Shader::Slot::Kind::Color,   Math::Vector4(1.f, 1.f, 1.f, 1.f) },
        { "baseColorTex",         Shader::Slot::Kind::Texture },
        { "metallic",             Shader::Slot::Kind::Float,   Math::Vector4(0.f), 0.f, 1.f },
        { "roughness",            Shader::Slot::Kind::Float,   Math::Vector4(1.f), 0.f, 1.f },
        { "ior",                  Shader::Slot::Kind::Float,   Math::Vector4(1.5f), 1.f, 3.f },
        { "specular",             Shader::Slot::Kind::Float,   Math::Vector4(1.f), 0.f, 1.f },
        { "specularColor",        Shader::Slot::Kind::Color3,  Math::Vector4(1.f) },
        { "metallicRoughnessTex", Shader::Slot::Kind::Texture },
        { "normalTex",            Shader::Slot::Kind::Texture },
        { "normalScale",          Shader::Slot::Kind::Float,   Math::Vector4(1.f) },
        { "occlusionTex",         Shader::Slot::Kind::Texture },
        { "occlusionStrength",    Shader::Slot::Kind::Float,   Math::Vector4(1.f), 0.f, 1.f },
        { "emissive",             Shader::Slot::Kind::Color3,  Math::Vector4(0.f) },
        { "emissiveTex",          Shader::Slot::Kind::Texture },
        { "alphaMode",            Shader::Slot::Kind::Choice,  Math::Vector4(0.f), 0.f, 0.f, cAlphaModes },
        { "alphaCutoff",          Shader::Slot::Kind::Float,   Math::Vector4(0.5f), 0.f, 1.f },
        { "doubleSided",          Shader::Slot::Kind::Bool,    Math::Vector4(0.f) },
    };
}

/// Shader::Impl class
class Shader::Impl
{
    CLASS_NO_DEFAULT_CTOR(Impl);
    CLASS_NO_COPY_MOVE(Impl);
    CLASS_PTR_UNIQUEMAKER(Impl);
    friend class Shader;

public:
    /// constructs a shader
    explicit Impl(const EngineWeakPtr &engine, std::string_view name) : mEngine(engine), mName(name), mShaderId(Id::Invalid) {}

    /// destructor
    ~Impl() { Release(); }

    /// register shader name / path
    static void Register(std::string_view name, std::string_view path)
    {
        // register asset
        mAssetPaths.insert_or_assign(std::string(name), path);
    }

    /// find shader path from name
    static Expected<std::string_view> Find(std::string_view name)
    {
        // find asset
        auto it = mAssetPaths.find(name);
        if (it != mAssetPaths.end())
        {
            return it->second;
        }

        // none found
        return Expected<std::string_view>::Unexpected(std::format("Shader path for '{}' not found", name));
    }

    /// save a shader
    bool Save() const
    {
        return true;
    }

    /// load a shader from its source, a shader has no source format yet: it comes only from its Library entry or from code
    bool Load()
    {
        return false;
    }

    // release a shader
    void Release()
    {
        if (Id::Invalid != mShaderId)
        {
            Id::Type shaderId = mShaderId;
            mShaderId = Id::Invalid;
            if (auto engineLock = mEngine.lock())
            {
                engineLock->ReleaseShader(shaderId);
            }
        }
    }

    /// serialize, the shader is described by its name, the platform builds it
    void Serialize(Serialized::Type &out, bool packed) const
    {
        out = packed ? Serialized::Type::array() : Serialized::Type::object();
        Serialized::SerializeValue(out, packed, Hidden::cNameToken, Hidden::cNameTokenPacked, mName);
    }

    /// deserialize
    void Deserialize(const Serialized::Type &in, bool packed)
    {
        Serialized::Type name = {};
        if (!Serialized::DeserializeValue(in, packed, Hidden::cNameToken, Hidden::cNameTokenPacked, name) || !name.is_string())
        {
            throw std::runtime_error("shader data is incomplete");
        }
        mName = name.get<std::string>();
    }

    /// get shader name
    const std::string &Name()
    {
        return mName;
    }

    /// get shader id
    Id::Type GetShaderId()
    {
        return mShaderId;
    }

    /// set shader id
    void SetShaderId(Id::Type shaderId)
    {
        mShaderId = shaderId;
    }

    /// engine pointer
    EngineWeakPtr mEngine;

    /// shader name
    std::string mName;

    /// engine shader id
    Id::Type mShaderId;

    /// static map of asset names to paths
    static StringMap<std::string> mAssetPaths;
};

StringMap<std::string> Shader::Impl::mAssetPaths;

//==============================================================================================================================================================================

/// constructs a shader
Shader::Shader(const EngineWeakPtr &engine, const std::filesystem::path &path, std::string_view name) : Asset(Type(), path), mImpl(Shader::Impl::MakeUniquePtr(engine, name)) {}

/// destroys shader
Shader::~Shader()
{
    Release();
}

/// creates a smart pointer version of the shader asset
Expected<AssetPtr> Shader::MakePtr(EngineWeakPtr &engine, const std::filesystem::path &path, std::string_view name)
{
    AssetPtr shaderPtr = AssetPtr(new Shader(engine, path, name));
    if (!shaderPtr)
    {
        return Expected<AssetPtr>::Unexpected(std::format("Unable to load ({} - {}) shader resource", path.generic_string(), name));
    }
    ShaderPtr ptr = static_pointer_cast<Shader>(shaderPtr);
    if (auto engineLock = engine.lock())
    {
        ptr->mImpl->mShaderId = engineLock->CreateShader(ptr);
        if (ptr->mImpl->mShaderId == Id::Invalid)
        {
            return Expected<AssetPtr>::Unexpected(std::format("Unable to create ({} - {}) shader resource", path.generic_string(), name));
        }
    }
    return shaderPtr;
}

/// register shader name / path
void Shader::Register(std::string_view name, std::string_view path)
{
    Shader::Impl::Register(name, path);
}

/// find shader path from name
Expected<std::string_view> Shader::Find(std::string_view name)
{
    return Shader::Impl::Find(name);
}

/// shaders are shared between all users of the same path
bool Shader::Shareable() const
{
    return true;
}

/// shaders are cached in the Library
bool Shader::SupportsLibrary() const
{
    return true;
}

/// serialize
void Shader::Serialize(Serialized::Type &out, bool packed) const
{
    mImpl->Serialize(out, packed);
}

/// deserialize
void Shader::Deserialize(const Serialized::Type &in, bool packed)
{
    mImpl->Deserialize(in, packed);
}

/// save a shader
bool Shader::Save() const
{
    return mImpl->Save();
}

/// load a shader
bool Shader::Load()
{
    return mImpl->Load();
}

/// release a shader
void Shader::Release()
{
    mImpl->Release();
}

/// get shader name
const std::string &Shader::Name()
{
    return mImpl->Name();
}

/// slots of the shader, by its name, none for a shader that declares none
std::span<const Shader::Slot> Shader::Slots() const
{
    if (mImpl->mName == cStandardName)
    {
        return Hidden::cStandardSlots;
    }
    return {};
}

/// slot of the shader with the name, nullptr when it has none
const Shader::Slot *Shader::FindSlot(std::string_view name) const
{
    for (const Slot &slot : Slots())
    {
        if (slot.mName == name)
        {
            return &slot;
        }
    }
    return nullptr;
}
/// get shader id
Id::Type Shader::GetShaderId()
{
    return mImpl->GetShaderId();
}

/// set shader id
void Shader::SetShaderId(Id::Type shaderId)
{
    mImpl->SetShaderId(shaderId);
}
