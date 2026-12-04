//==============================================================================================================================================================================
/// \file
/// \brief     SerializedData helper interface
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================
#pragma once

#include "lHash.h"
#include "lUUID.h"

/// \cond
#include <nlohmann/json.hpp>
/// \endcond

/// Lumen namespace
namespace Lumen
{
    /// Serialized namespace
    namespace Serialized
    {
        /// serialized type alias
        using Type = nlohmann::basic_json<nlohmann::ordered_map>;

        /// UUID token
        extern const std::string cUUIDToken;

        /// UUID token packed
        extern const Hash cUUIDTokenPacked;

        /// type token
        extern const std::string cTypeToken;

        /// type token packed
        extern const Hash cTypeTokenPacked;

        /// transform token
        extern const std::string cTransformToken;

        /// transform token packed
        extern const Hash cTransformTokenPacked;

        /// components token
        extern const std::string cComponentsToken;

        /// components token packed
        extern const Hash cComponentsTokenPacked;

        /// position token
        extern const std::string cPositionToken;

        /// position token packed
        extern const Hash cPositionTokenPacked;

        /// rotation token
        extern const std::string cRotationToken;

        /// rotation token packed
        extern const Hash cRotationTokenPacked;

        /// scale token
        extern const std::string cScaleToken;

        /// scale token packed
        extern const Hash cScaleTokenPacked;

        /// background color token
        extern const std::string cBackgroundColorToken;

        /// background color token packed
        extern const Hash cBackgroundColorTokenPacked;

        /// field of view token
        extern const std::string cFieldOfViewToken;

        /// field of view token packed
        extern const Hash cFieldOfViewTokenPacked;

        /// near plane token
        extern const std::string cNearPlaneToken;

        /// near plane token packed
        extern const Hash cNearPlaneTokenPacked;

        /// far plane token
        extern const std::string cFarPlaneToken;

        /// far plane token packed
        extern const Hash cFarPlaneTokenPacked;

        /// color token, the color of a light
        extern const std::string cColorToken;

        /// color token packed
        extern const Hash cColorTokenPacked;

        /// intensity token, the intensity of a light
        extern const std::string cIntensityToken;

        /// intensity token packed
        extern const Hash cIntensityTokenPacked;

        /// range token, the range of a light
        extern const std::string cRangeToken;

        /// range token packed
        extern const Hash cRangeTokenPacked;

        /// inner cone angle token, the inner cone of a spot light
        extern const std::string cInnerConeAngleToken;

        /// inner cone angle token packed
        extern const Hash cInnerConeAngleTokenPacked;

        /// outer cone angle token, the outer cone of a spot light
        extern const std::string cOuterConeAngleToken;

        /// outer cone angle token packed
        extern const Hash cOuterConeAngleTokenPacked;

        /// mesh type token
        extern const std::string cMeshTypeToken;

        /// mesh type token packed
        extern const Hash cMeshTypeTokenPacked;

        /// properties token
        extern const std::string cPropertiesToken;

        /// properties token packed
        extern const Hash cPropertiesTokenPacked;

        /// texture type token
        extern const std::string cTextureTypeToken;

        /// texture type token packed
        extern const Hash cTextureTypeTokenPacked;

        /// shader type token
        extern const std::string cShaderTypeToken;

        /// shader type token packed
        extern const Hash cShaderTypeTokenPacked;

        /// name token
        extern const std::string cNameToken;

        /// name token packed
        extern const Hash cNameTokenPacked;

        /// children token, the entities nested in an entity
        extern const std::string cChildrenToken;

        /// children token packed
        extern const Hash cChildrenTokenPacked;

        /// asset info token, the asset info stored in a Library entry
        extern const std::string cAssetInfoToken;

        /// asset info token packed
        extern const Hash cAssetInfoTokenPacked;

        /// path token
        extern const std::string cPathToken;

        /// path token packed
        extern const Hash cPathTokenPacked;

        /// asset token, the asset data stored in a Library entry
        extern const std::string cAssetToken;

        /// asset token packed
        extern const Hash cAssetTokenPacked;

        /// source token, the stamp of the source of a Library entry (its last write time and its size)
        extern const std::string cSourceToken;

        /// source token packed
        extern const Hash cSourceTokenPacked;

        /// import stamp token, what an imported asset was imported with (its importer, the version of the importer and its settings)
        extern const std::string cImportStampToken;

        /// import stamp token packed
        extern const Hash cImportStampTokenPacked;

        /// vertices token, the vertices of a mesh
        extern const std::string cVerticesToken;

        /// vertices token packed
        extern const Hash cVerticesTokenPacked;

        /// indices token, the indices of the triangles of a mesh
        extern const std::string cIndicesToken;

        /// indices token packed
        extern const Hash cIndicesTokenPacked;

        /// sub-meshes token, the index ranges of a mesh, each with its IndexStart, IndexCount, Name and Material
        extern const std::string cSubMeshesToken;

        /// sub-meshes token packed
        extern const Hash cSubMeshesTokenPacked;

        /// index start token, the first index of a sub-mesh
        extern const std::string cIndexStartToken;

        /// index start token packed
        extern const Hash cIndexStartTokenPacked;

        /// index count token, the number of indices of a sub-mesh
        extern const std::string cIndexCountToken;

        /// index count token packed
        extern const Hash cIndexCountTokenPacked;

        /// material token, the key of the material of a sub-mesh in the package of its mesh
        extern const std::string cMaterialToken;

        /// material token packed
        extern const Hash cMaterialTokenPacked;

        /// materials token, the materials of a renderer, one per sub-mesh of its mesh
        extern const std::string cMaterialsToken;

        /// materials token packed
        extern const Hash cMaterialsTokenPacked;

        /// serialized value
        inline void SerializeValue(Type &out, bool packed, const std::string &key, const Hash &keyPacked, const Type &value)
        {
            if (packed)
            {
                out.push_back(keyPacked);
                out.push_back(value);
            }
            else
            {
                out[key] = value;
            }
        }

        /// deserialize value
        inline bool DeserializeValue(const Type &in, bool packed, std::string keyToken, Hash keyTokenPacked, Type &value)
        {
            if (packed)
            {
                if (in.is_array())
                {
                    for (size_t i = 1; i < in.size(); i += 2)
                    {
                        const auto &obj = in[i - 1];
                        if (obj.is_number_unsigned() && obj.get<Hash>() == keyTokenPacked)
                        {
                            value = in[i];
                            return true;
                        }
                    }
                }
            }
            else
            {
                if (in.contains(keyToken))
                {
                    value = in[keyToken];
                    return true;
                }
            }
            return false;
        }

        /// serialize UUID
        inline void SerializeUUID(Type &out, bool packed, const std::string &key, const Hash &keyPacked, const UUID &uuid)
        {
            if (packed)
            {
                const byte *ptr = reinterpret_cast<const byte *>(&uuid);
                out.push_back(keyPacked);
                out.push_back(Type::binary({ ptr, ptr + 8 }));
            }
            else
            {
                out[key] = UUIDToString(uuid);
            }
        }

        /// deserialize UUID
        inline bool DeserializeUUID(const Type &in, bool packed, std::string keyToken, Hash keyTokenPacked, UUID &uuid)
        {
            if (packed)
            {
                if (in.is_array())
                {
                    for (size_t i = 1; i < in.size(); i += 2)
                    {
                        const auto &obj = in[i - 1];
                        if (obj.is_number_unsigned() && obj.get<Hash>() == keyTokenPacked)
                        {
                            const auto &value = in[i];
                            if (value.is_binary())
                            {
                                const auto &binary = value.get_binary();
                                if (binary.size() == 8)
                                {
                                    uuid = *reinterpret_cast<const UUID *>(binary.data());
                                    return true;
                                }
                            }
                        }
                    }
                }
            }
            else
            {
                if (in.contains(keyToken) && in[keyToken].is_string())
                {
                    uuid = UUIDFromString(in[keyToken].get<std::string>());
                    return true;
                }
            }
            return false;
        }
    }
}
