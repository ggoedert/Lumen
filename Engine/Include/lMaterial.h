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
        /// stamp an import of the material would have now, for a material inside a package (a glTF file), from its importer and the meta of
        /// its asset info, HASH_INVALID for a material file, which is not imported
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

        /// get the value of a property: the one the material sets, else the default of the slot of its shader, an error when neither has it
        /// (a texture slot left unset is an empty TexturePtr)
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
