//==============================================================================================================================================================================
/// \file
/// \brief     DrawPrimitive interface
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================
#pragma once

#include "lAmbient.h"
#include "lId.h"
#include "lMath.h"
#include "lRenderCommand.h"

/// Lumen namespace
namespace Lumen
{
    CLASS_UNIQUE_PTR_DEF(DrawPrimitive);

    /// DrawPrimitive class
    class DrawPrimitive : public RenderCommand
    {
        CLASS_NO_DEFAULT_CTOR(DrawPrimitive);
        OBJECT_TYPEINFO;

    public:
        /// how much light a surface that is no metal reflects seen straight on (F0), the 4% of an index of refraction of 1.5
        static constexpr Math::Vector3 cDefaultSpecular = Math::Vector3(0.04f, 0.04f, 0.04f);

        /// construct unique pointer, the texture may be Id::Invalid, the platform then draws with a white texture of its own
        static DrawPrimitiveUniquePtr MakeUniquePtr(Id::Type meshId, Id::Type shaderId, Id::Type texId, const Math::Matrix44 &world,
            const Math::Vector4 &color = Math::Vector4(1.f, 1.f, 1.f, 1.f), const Math::Vector3 &emissive = Math::Vector3(0.f, 0.f, 0.f), uint32_t subMesh = 0,
            float metallic = 0.f, float roughness = 1.f, const Math::Vector3 &ambient = Ambient::cDefaultColor,
            const Math::Vector3 &specular = cDefaultSpecular)
        {
            return DrawPrimitiveUniquePtr(new DrawPrimitive(meshId, shaderId, texId, world, color, emissive, subMesh, metallic, roughness, ambient, specular));
        };

        /// destroys draw primitive
        ~DrawPrimitive() override = default;

        /// mesh
        Id::Type mMeshId;

        /// shader
        Id::Type mShaderId;

        /// texture, Id::Invalid when the material has none
        Id::Type mTexId;

        /// world matrix
        Math::Matrix44 mWorld;

        /// color the texture is multiplied by, the base color of the material (its alpha is not drawn yet)
        Math::Vector4 mColor;

        /// color the surface gives off, the emissive color of the material
        Math::Vector3 mEmissive;

        /// part of the mesh that is drawn, the index of its sub-mesh
        uint32_t mSubMesh;

        /// how metallic the surface is, 0 to 1, the metallic of the material
        float mMetallic;

        /// how rough the surface is, 0 (a mirror) to 1, the roughness of the material
        float mRoughness;

        /// the ambient light of the object, from the ambient volumes at its center
        Math::Vector3 mAmbient;

        /// how much light the surface reflects seen straight on (F0) where it is no metal, from the ior, specular and specularColor of the material
        Math::Vector3 mSpecular;

    private:
        /// constructor
        explicit DrawPrimitive(Id::Type meshId, Id::Type shaderId, Id::Type texId, const Math::Matrix44 &world, const Math::Vector4 &color,
            const Math::Vector3 &emissive, uint32_t subMesh, float metallic, float roughness, const Math::Vector3 &ambient,
            const Math::Vector3 &specular) :
            RenderCommand(Type()), mMeshId(meshId), mShaderId(shaderId), mTexId(texId), mWorld(world), mColor(color), mEmissive(emissive),
            mSubMesh(subMesh), mMetallic(metallic), mRoughness(roughness), mAmbient(ambient), mSpecular(specular) {}
    };
}
