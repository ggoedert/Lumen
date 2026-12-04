//==============================================================================================================================================================================
/// \file
/// \brief     SerializedData helper
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================

#include "lSerializedData.h"

/// \cond
#include <unordered_map>
/// \endcond

using namespace Lumen;

/// hash of a token, the key of its value in packed data, checked in every build: two tokens with the same hash would read each other's values
static Hash PackToken(const std::string &token)
{
    // function local, the tokens are hashed during static initialization
    static std::unordered_map<Hash, std::string> tokens;
    const Hash hash = HashString(token.c_str());
    auto [tokenIt, added] = tokens.emplace(hash, token);
    L_CHECK_MSG(added || (tokenIt->second == token), "Hash collision detected for the serialization tokens '{}' and '{}'", tokenIt->second, token);
    return hash;
}

const std::string Serialized::cUUIDToken = std::string("UUID");
const Hash        Serialized::cUUIDTokenPacked = PackToken(Serialized::cUUIDToken);

const std::string Serialized::cTypeToken = std::string("Type");
const Hash        Serialized::cTypeTokenPacked = PackToken(Serialized::cTypeToken);

const std::string Serialized::cTransformToken = std::string("Transform");
const Hash        Serialized::cTransformTokenPacked = PackToken(Serialized::cTransformToken);

const std::string Serialized::cComponentsToken = std::string("Components");
const Hash        Serialized::cComponentsTokenPacked = PackToken(Serialized::cComponentsToken);

const std::string Serialized::cPositionToken = std::string("Position");
const Hash        Serialized::cPositionTokenPacked = PackToken(Serialized::cPositionToken);
const std::string Serialized::cRotationToken = std::string("Rotation");
const Hash        Serialized::cRotationTokenPacked = PackToken(Serialized::cRotationToken);
const std::string Serialized::cScaleToken = std::string("Scale");
const Hash        Serialized::cScaleTokenPacked = PackToken(Serialized::cScaleToken);

const std::string Serialized::cBackgroundColorToken = std::string("BackgroundColor");
const Hash        Serialized::cBackgroundColorTokenPacked = PackToken(Serialized::cBackgroundColorToken);

const std::string Serialized::cFieldOfViewToken = std::string("FieldOfView");
const Hash        Serialized::cFieldOfViewTokenPacked = PackToken(Serialized::cFieldOfViewToken);
const std::string Serialized::cNearPlaneToken = std::string("NearPlane");
const Hash        Serialized::cNearPlaneTokenPacked = PackToken(Serialized::cNearPlaneToken);
const std::string Serialized::cFarPlaneToken = std::string("FarPlane");
const Hash        Serialized::cFarPlaneTokenPacked = PackToken(Serialized::cFarPlaneToken);

const std::string Serialized::cColorToken = std::string("Color");
const Hash        Serialized::cColorTokenPacked = PackToken(Serialized::cColorToken);
const std::string Serialized::cIntensityToken = std::string("Intensity");
const Hash        Serialized::cIntensityTokenPacked = PackToken(Serialized::cIntensityToken);
const std::string Serialized::cRangeToken = std::string("Range");
const Hash        Serialized::cRangeTokenPacked = PackToken(Serialized::cRangeToken);
const std::string Serialized::cInnerConeAngleToken = std::string("InnerConeAngle");
const Hash        Serialized::cInnerConeAngleTokenPacked = PackToken(Serialized::cInnerConeAngleToken);
const std::string Serialized::cOuterConeAngleToken = std::string("OuterConeAngle");
const Hash        Serialized::cOuterConeAngleTokenPacked = PackToken(Serialized::cOuterConeAngleToken);

const std::string Serialized::cMeshTypeToken = std::string("Mesh");
const Hash        Serialized::cMeshTypeTokenPacked = PackToken(Serialized::cMeshTypeToken);

const std::string Serialized::cPropertiesToken = std::string("Properties");
const Hash        Serialized::cPropertiesTokenPacked = PackToken(Serialized::cPropertiesToken);
const std::string Serialized::cTextureTypeToken = std::string("Texture");
const Hash        Serialized::cTextureTypeTokenPacked = PackToken(Serialized::cTextureTypeToken);

const std::string Serialized::cShaderTypeToken = std::string("Shader");
const Hash        Serialized::cShaderTypeTokenPacked = PackToken(Serialized::cShaderTypeToken);
const std::string Serialized::cNameToken = std::string("Name");
const Hash        Serialized::cNameTokenPacked = PackToken(Serialized::cNameToken);

const std::string Serialized::cChildrenToken = std::string("Children");
const Hash        Serialized::cChildrenTokenPacked = PackToken(Serialized::cChildrenToken);

const std::string Serialized::cAssetInfoToken = std::string("AssetInfo");
const Hash        Serialized::cAssetInfoTokenPacked = PackToken(Serialized::cAssetInfoToken);
const std::string Serialized::cPathToken = std::string("Path");
const Hash        Serialized::cPathTokenPacked = PackToken(Serialized::cPathToken);

const std::string Serialized::cAssetToken = std::string("Asset");
const Hash        Serialized::cAssetTokenPacked = PackToken(Serialized::cAssetToken);

const std::string Serialized::cSourceToken = std::string("Source");
const Hash        Serialized::cSourceTokenPacked = PackToken(Serialized::cSourceToken);

const std::string Serialized::cImportStampToken = std::string("ImportStamp");
const Hash        Serialized::cImportStampTokenPacked = PackToken(Serialized::cImportStampToken);

const std::string Serialized::cVerticesToken = std::string("Vertices");
const Hash        Serialized::cVerticesTokenPacked = PackToken(Serialized::cVerticesToken);
const std::string Serialized::cIndicesToken = std::string("Indices");
const Hash        Serialized::cIndicesTokenPacked = PackToken(Serialized::cIndicesToken);
const std::string Serialized::cSubMeshesToken = std::string("SubMeshes");
const Hash        Serialized::cSubMeshesTokenPacked = PackToken(Serialized::cSubMeshesToken);
const std::string Serialized::cIndexStartToken = std::string("IndexStart");
const Hash        Serialized::cIndexStartTokenPacked = PackToken(Serialized::cIndexStartToken);
const std::string Serialized::cIndexCountToken = std::string("IndexCount");
const Hash        Serialized::cIndexCountTokenPacked = PackToken(Serialized::cIndexCountToken);
const std::string Serialized::cMaterialToken = std::string("Material");
const Hash        Serialized::cMaterialTokenPacked = PackToken(Serialized::cMaterialToken);
const std::string Serialized::cMaterialsToken = std::string("Materials");
const Hash        Serialized::cMaterialsTokenPacked = PackToken(Serialized::cMaterialsToken);
