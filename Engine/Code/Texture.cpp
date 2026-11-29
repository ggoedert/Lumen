//==============================================================================================================================================================================
/// \file
/// \brief     Texture
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================

#include "lTexture.h"
#include "lStringMap.h"
#include "lEngine.h"
#include "lAssetManager.h"
#include "lTextureImporter.h"
#include "lDebugLog.h"

/// \cond
#include <cstring>
/// \endcond

using namespace Lumen;

/// Texture::Impl class
class Texture::Impl
{
    CLASS_NO_DEFAULT_CTOR(Impl);
    CLASS_NO_COPY_MOVE(Impl);
    CLASS_PTR_UNIQUEMAKER(Impl);
    friend class Texture;

public:
    /// constructs texture
    explicit Impl(Texture &owner, const EngineWeakPtr &engine) : mOwner(owner), mEngine(engine), mInfo({-1, -1}), mTextureId(Id::Invalid) {}

    /// destructor
    ~Impl() { Release(); }

    /// register texture name / path
    static void Register(std::string_view name, std::string_view path)
    {
        // register asset
        mAssetPaths.insert_or_assign(std::string(name), path);
    }

    /// find texture path from name
    static Expected<std::string_view> Find(std::string_view name)
    {
        // find asset
        auto it = mAssetPaths.find(name);
        if (it != mAssetPaths.end())
        {
            return it->second;
        }

        // none found
        return Expected<std::string_view>::Unexpected(std::format("Texture path for '{}' not found", name));
    }

    /// save texture
    bool Save() const
    {
        return true;
    }

    /// load texture, it imports the source with the importer of its path and the meta of its asset info, a texture that can not be imported
    /// is a magenta pixel and the load fails
    bool Load()
    {
#ifdef EDITOR
        const std::filesystem::path &path = mOwner.Path();
        auto assetInfoExpected = AssetManager::GetAssetInfo(path);
        if (!assetInfoExpected)
        {
            Lumen::DebugLog::Error("Unable to import texture {}, {}", path.generic_string(), assetInfoExpected.Error());
            PushPlaceholder();
            return false;
        }
        const Serialized::Type &meta = assetInfoExpected.Value()->Meta();
        auto dataExpected = TextureImporter::Import(path, meta);
        if (!dataExpected)
        {
            Lumen::DebugLog::Error("Unable to import texture {}, {}", path.generic_string(), dataExpected.Error());
            PushPlaceholder();
            return false;
        }
        Data &data = dataExpected.Value();
        try
        {
            PushTextureData(data.mInfo, std::move(data.mPixels));
        }
        catch (const std::exception &e)
        {
            Lumen::DebugLog::Error("Unable to import texture {}, {}", path.generic_string(), e.what());
            return false;
        }
        mImportStamp = TextureImporter::Stamp(path, meta);
        return true;
#else
        // a game build never imports, a texture comes from its Library entry
        PushPlaceholder();
        return false;
#endif
    }

    /// push the magenta pixel of a texture that has no pixels of its own
    void PushPlaceholder()
    {
        PushTextureData({ 1, 1 }, { 255, 0, 255, 255 });
        mImportStamp = HASH_INVALID;
    }

#ifdef EDITOR
    /// stamp an import of the texture would have now, from its importer and the meta of its asset info
    Hash CurrentImportStamp() const
    {
        auto assetInfoExpected = AssetManager::GetAssetInfo(mOwner.Path());
        return assetInfoExpected ? TextureImporter::Stamp(mOwner.Path(), assetInfoExpected.Value()->Meta()) : HASH_INVALID;
    }
#endif

    /// release texture
    void Release()
    {
        if (Id::Invalid != mTextureId)
        {
            Id::Type textureId = mTextureId;
            mTextureId = Id::Invalid;
            if (auto engineLock = mEngine.lock())
            {
                engineLock->ReleaseTexture(textureId);
            }
        }
    }

    /// serialize texture, throws if not available
    void Serialize(Serialized::Type &out, bool packed) const
    {
        if (!mTextureData.Valid())
        {
            throw std::runtime_error("texture pixels are not available");
        }
        const byte *begin = mTextureData.data();
        out = Serialized::Type::object();
        out["Width"] = mInfo.mWidth;
        out["Height"] = mInfo.mHeight;
        out["Pixels"] = Serialized::Type::binary(std::vector<byte>(begin, begin + mTextureData.size()));
        out[Serialized::cImportStampToken] = mImportStamp;
    }

    /// deserialize texture, throws on bad data, and in the editor when it was imported with other settings or another version of its importer
    /// than an import would use now
    void Deserialize(const Serialized::Type &in, bool packed)
    {
        if (!in.is_object() || !in.contains("Width") || !in.contains("Height") || !in.contains("Pixels"))
        {
            throw std::runtime_error("texture data is incomplete");
        }
        auto stampIt = in.find(Serialized::cImportStampToken);
        const Hash importStamp = ((stampIt != in.end()) && stampIt->is_number_unsigned()) ? stampIt->get<Hash>() : HASH_INVALID;
#ifdef EDITOR
        // the source file did not change but its .info or its importer may have, a game build never imports and keeps what it has
        if (importStamp != CurrentImportStamp())
        {
            throw OutOfDate("the import settings or the importer changed");
        }
#endif
        const int width = in["Width"].get<int>();
        const int height = in["Height"].get<int>();
        const auto &pixels = in["Pixels"];
        if ((width <= 0) || (height <= 0) || !pixels.is_binary())
        {
            throw std::runtime_error("texture data is invalid");
        }

        const std::vector<byte> &binary = pixels.get_binary();
        if (binary.size() != static_cast<size_t>(width) * static_cast<size_t>(height) * 4)
        {
            throw std::runtime_error("texture pixel data has the wrong size");
        }

        PushTextureData({width, height}, binary);
        mImportStamp = importStamp;
    }

    /// push texture data
    void PushTextureData(const Info &textureInfo, UniqueByteArray textureData)
    {
        mInfo = textureInfo;

        if (auto engineLock = mEngine.lock())
        {
            if (mTextureId != Id::Invalid)
            {
                engineLock->ReleaseTexture(mTextureId);
            }
            mTextureId = engineLock->CreateTexture(mOwner.shared_from_this(), mInfo.mWidth, mInfo.mHeight);
        }
        if (mTextureId == Id::Invalid)
        {
            throw std::runtime_error(std::format("Failed to create texture size {} {}", mInfo.mWidth, mInfo.mHeight));
        }

        mTextureData = std::move(textureData);
    }

    /// pop texture data
    UniqueByteArray PopTextureData()
    {
        // a platform that reloads the texture data asks for it again later, it gets a copy and the texture keeps its data
        auto engineLock = mEngine.lock();
        if (engineLock && engineLock->ReloadsTextureData() && mTextureData.Valid())
        {
            return UniqueByteArray(std::span<const byte>(mTextureData.data(), mTextureData.size()));
        }
        return std::move(mTextureData);
    }

    /// owner
    Texture &mOwner;

    /// engine pointer
    EngineWeakPtr mEngine;

    /// texture info
    Info mInfo;

    /// texture data
    UniqueByteArray mTextureData;

    /// stamp of the import that made the pixels, stored in the Library entry, HASH_INVALID when unknown (a builtin or a placeholder)
    Hash mImportStamp = HASH_INVALID;

    /// engine texture id
    Id::Type mTextureId;

    /// static map of asset names to paths
    static StringMap<std::string> mAssetPaths;
};

StringMap<std::string> Texture::Impl::mAssetPaths;

//==============================================================================================================================================================================

/// constructs texture
Texture::Texture(const EngineWeakPtr &engine, const std::filesystem::path &path) :
    Asset(Type(), path), mImpl(Texture::Impl::MakeUniquePtr(*this, engine)) {}

/// destroys texture
Texture::~Texture()
{
    Release();
}

/// creates a smart pointer version of the texture asset
AssetPtr Texture::MakePtr(EngineWeakPtr &engine, const std::filesystem::path &path)
{
    auto ptr = TexturePtr(new Texture(engine, path));
    return ptr;
}

/// register texture name / path
void Texture::Register(std::string_view name, std::string_view path)
{
    Texture::Impl::Register(name, path);
}

/// find texture path from name
Expected<std::string_view> Texture::Find(std::string_view name)
{
    return Texture::Impl::Find(name);
}

/// textures are shared between all users of the same path
bool Texture::Shareable() const
{
    return true;
}

/// textures are cached in the Library
bool Texture::SupportsLibrary() const
{
    return true;
}

/// serialize
void Texture::Serialize(Serialized::Type &out, bool packed) const
{
    mImpl->Serialize(out, packed);
}

/// deserialize
void Texture::Deserialize(const Serialized::Type &in, bool packed)
{
    mImpl->Deserialize(in, packed);
}

/// whether the pixels are available
bool Texture::HasTextureData() const
{
    return mImpl->mTextureData.Valid();
}

/// save texture
bool Texture::Save() const
{
    return mImpl->Save();
}

/// load texture
bool Texture::Load()
{
    return mImpl->Load();
}

/// release texture
void Texture::Release()
{
    mImpl->Release();
}

/// get texture id
Id::Type Texture::GetTextureId()
{
    return mImpl->mTextureId;
}

/// push texture data
void Texture::PushTextureData(const Info &textureInfo, UniqueByteArray textureData)
{
    mImpl->PushTextureData(textureInfo, std::move(textureData));
}

/// pop texture data
UniqueByteArray Texture::PopTextureData()
{
    return mImpl->PopTextureData();
}
