//==============================================================================================================================================================================
/// \file
/// \brief     Shader interface
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================
#pragma once

#include "lDefs.h"
#include "lAsset.h"
#include "lAssetManager.h"
#include "lEngine.h"
#include "lMath.h"

/// \cond
#include <span>
/// \endcond

/// Lumen namespace
namespace Lumen
{
    CLASS_PTR_DEF(Shader);
    CLASS_WEAK_PTR_DEF(Shader);

    /// Shader class
    class Shader : public Asset
    {
        CLASS_NO_DEFAULT_CTOR(Shader);
        CLASS_NO_COPY_MOVE(Shader);
        OBJECT_TYPEINFO;

    public:
        /// a value a shader takes from its material: a material stores the slots it sets, a slot it leaves unset has the default of the slot
        struct Slot
        {
            /// what the value of a slot is
            enum class Kind
            {
                Float,   ///< float, between mMin and mMax when mMin is below mMax
                Int,     ///< int
                Bool,    ///< bool
                Color,   ///< Math::Vector4, red, green, blue and alpha
                Color3,  ///< Math::Vector3, red, green and blue
                Choice,  ///< int, the index of one of mChoices
                Texture  ///< a texture, the renderer draws a slot without one with a texture of its own (white)
            };

            /// name, the material stores the value under it
            std::string_view mName;

            /// what the value is
            Kind mKind = Kind::Float;

            /// default value: x for a Float, an Int, a Choice and a Bool (not 0 is true), x, y, z for a Color3, all four for a Color, none for a Texture
            Math::Vector4 mDefault = Math::Vector4(0.f, 0.f, 0.f, 0.f);

            /// lowest value of a Float
            float mMin = 0.f;

            /// highest value of a Float
            float mMax = 0.f;

            /// names of the choices of a Choice
            std::span<const char *const> mChoices = {};
        };

        /// name of the standard shader, the material of glTF: base color, metallic and roughness, normal, occlusion, emissive, alpha
        static constexpr std::string_view cStandardName = "Standard";

        /// creates a smart pointer version of the shader asset
        static Expected<AssetPtr> MakePtr(EngineWeakPtr &engine, const std::filesystem::path &path, std::string_view name);

        /// register shader name / path
        static void Register(std::string_view name, std::string_view path);

        /// find shader path from name
        static Expected<std::string_view> Find(std::string_view name);

        /// destroys shader
        ~Shader() override;

        /// shaders are shared between all users of the same path
        [[nodiscard]] bool Shareable() const override;

        /// shaders are cached in the Library
        [[nodiscard]] bool SupportsLibrary() const override;

        /// serialize
        void Serialize(Serialized::Type &out, bool packed) const override;

        /// deserialize
        void Deserialize(const Serialized::Type &in, bool packed) override;

        /// save a shader
        bool Save() const override;

        /// load a shader
        bool Load() override;

        /// release a shader
        void Release() override;

        /// get shader name
        const std::string &Name();

        /// slots of the shader, the values it takes from a material, by the name of the shader, none for a shader that declares none
        [[nodiscard]] std::span<const Slot> Slots() const;

        /// slot of the shader with the name, nullptr when it has none
        [[nodiscard]] const Slot *FindSlot(std::string_view name) const;

        /// get shader id
        Id::Type GetShaderId();

        /// set shader id
        void SetShaderId(Id::Type shaderId);

    protected:
        /// constructs a shader
        explicit Shader(const EngineWeakPtr &engine, const std::filesystem::path &path, std::string_view name);

    private:
        /// private implementation
        CLASS_PIMPL_DEF(Impl);
    };
}
