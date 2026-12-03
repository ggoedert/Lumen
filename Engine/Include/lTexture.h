//==============================================================================================================================================================================
/// \file
/// \brief     Texture interface
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================
#pragma once

#include "lId.h"
#include "lUniqueByteArray.h"
#include "lExpected.h"
#include "lAsset.h"

/// Lumen namespace
namespace Lumen
{
    CLASS_PTR_DEF(Texture);
    CLASS_WEAK_PTR_DEF(Texture);
    CLASS_WEAK_PTR_DEF(Engine);

    /// Texture class
    class Texture : public Asset, public std::enable_shared_from_this<Texture>
    {
        CLASS_NO_DEFAULT_CTOR(Texture);
        CLASS_NO_COPY_MOVE(Texture);
        OBJECT_TYPEINFO;

    public:
        /// texture info
        struct Info
        {
            int mWidth; int mHeight;
        };

        /// pixels of a texture, what an importer makes: RGBA, 8 bits per channel, the top row first, width × height × 4 bytes
        struct Data
        {
            /// size
            Info mInfo { 0, 0 };

            /// pixels
            UniqueByteArray mPixels;
        };

        /// destroys texture
        ~Texture() override;

        /// creates a smart pointer version of the texture asset
        static AssetPtr MakePtr(EngineWeakPtr &engine, const std::filesystem::path &path);

        /// register texture name / path
        static void Register(std::string_view name, std::string_view path);

        /// find texture path from name
        static Expected<std::string_view> Find(std::string_view name);

        /// textures are shared between all users of the same path
        [[nodiscard]] bool Shareable() const override;

        /// textures are cached in the Library
        [[nodiscard]] bool SupportsLibrary() const override;

#ifdef EDITOR
        /// stamp an import of the texture would have now, from the importer of its path and the meta of its asset info, HASH_INVALID for a
        /// builtin texture
        [[nodiscard]] Hash ImportStamp() const override;

        /// list the size of the texture for the editor, read only, a texture has nothing to edit
        void GetEditorProperties(EditorProperties &properties) const override;
#endif

        /// serialize texture, throws if not available
        void Serialize(Serialized::Type &out, bool packed) const override;

        /// deserialize texture
        void Deserialize(const Serialized::Type &in, bool packed) override;

        /// whether the pixels are available (not yet consumed by the upload to the GPU, or kept because the platform reloads them)
        [[nodiscard]] bool HasTextureData() const;

        /// save texture
        bool Save() const override;

        /// load texture
        bool Load() override;

        /// release texture
        void Release() override;

        /// get texture id
        Id::Type GetTextureId();

        /// push texture data
        void PushTextureData(const Info &textureInfo, UniqueByteArray textureData);

        /// pop texture data, the texture keeps it (and gives a copy) when the platform reloads the texture data
        UniqueByteArray PopTextureData();

    private:
        /// constructs texture
        explicit Texture(const EngineWeakPtr &engine, const std::filesystem::path &path);

        /// private implementation
        CLASS_PIMPL_DEF(Impl);
    };
}
