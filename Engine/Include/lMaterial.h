//==============================================================================================================================================================================
/// \file
/// \brief     Material interface
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================
#pragma once

#include "lDefs.h"
#include "lExpected.h"
#include "lAsset.h"
#include "lTexture.h"
#include "lMath.h"

/// Lumen namespace
namespace Lumen
{
    CLASS_PTR_DEF(Material);
    CLASS_WEAK_PTR_DEF(Material);
    CLASS_PTR_DEF(Shader);

    /// Material class
    class Material : public Asset
    {
        CLASS_NO_DEFAULT_CTOR(Material);
        CLASS_NO_COPY_MOVE(Material);
        OBJECT_TYPEINFO;

    public:
        /// properties token
        static const std::string cPropertiesToken;

        /// properties token packed
        static const Hash cPropertiesTokenPacked;

        /// texture type token
        static const std::string cTextureTypeToken;

        /// texture type token packed
        static const Hash cTextureTypeTokenPacked;

        /// shader type token
        static const std::string cShaderTypeToken;

        /// shader type token packed
        static const Hash cShaderTypeTokenPacked;

        /// property value type: a Choice of a shader slot is an int, a Color a Vector4, a Color3 a Vector3
        using PropertyValue = std::variant<int, float, Lumen::TexturePtr, bool, Math::Vector3, Math::Vector4>;

        /// creates a smart pointer version of the Material
        static Expected<AssetPtr> MakePtr(const std::filesystem::path &path);

        /// register material name / path
        static void Register(std::string_view name, std::string_view path);

        /// find material path from name
        static Expected<std::string_view> Find(std::string_view name);

        /// materials are cached in the Library
        [[nodiscard]] bool SupportsLibrary() const override;

#ifdef EDITOR
        /// stamp an import of the material would have now: in a package, container file, from its importer and asset info meta; HASH_INVALID for a material file (not imported)
        [[nodiscard]] Hash ImportStamp() const override;
#endif

        /// serialize
        void Serialize(Serialized::Type &out, bool packed) const override;

        /// deserialize, on failure the material is left without shader and properties
        void Deserialize(const Serialized::Type &in, bool packed) override;

        /// save material
        bool Save() const override;

        /// load material
        bool Load() override;

        /// release material
        void Release() override;

        /// set property
        void SetProperty(std::string_view name, const PropertyValue &property);

        /// get property, only one the material sets
        [[nodiscard]] Expected<PropertyValue> GetProperty(std::string_view name) const;

        /// get a property value: the one the material sets, else the default of its shader slot, an error when neither has it (an unset texture slot is an empty TexturePtr)
        [[nodiscard]] Expected<PropertyValue> GetValue(std::string_view name) const;

        /// get shader
        [[nodiscard]] ShaderPtr GetShader() const;

        /// set shader
        void SetShader(const ShaderPtr &shader);

#ifdef EDITOR
        /// get the properties the editor shows
        void GetEditorProperties(EditorProperties &properties) const override;

        /// apply a property that was changed in the editor
        bool SetEditorProperty(const EditorProperty &property) override;
#endif

    private:
        /// constructs a material
        explicit Material(const std::filesystem::path &path);

        /// private implementation
        CLASS_PIMPL_DEF(Impl);
    };
}
